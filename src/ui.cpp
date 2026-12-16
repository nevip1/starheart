#include "ui.h"
#include "boot_intro.h"
#include "board.h"
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <initializer_list>

namespace ui {
Settings settings;
static Settings saved;
static uint16_t *canvas = nullptr;
static constexpr int Size=320, Offset=(466-Size)/2;
static constexpr int Clip=224, ClipBytes=Clip*Clip*2;
static constexpr uint16_t Ink=0xE71F, Blue=0x54BF, Quiet=0x7BEF, Panel=0x0843;
static bool inMenu=false, redraw=false, sdReady=false, clipReady=false, sdMounted=false;
static bool booting=false;
static BootIntro intro;
static unsigned item=0, clipFrames=0;
static const uint16_t colors[]={0x11D5,0x24BF,0x781F,0x04D1,0xB843};
static unsigned capacity=0;
static bool fileFound=false, scanned=false, buttonFocus=false;
static int lastFrame=-1;
static File clip;
#ifdef ESP32QSPI_SPI_HOST
static SPIClass sdBus(ESP32QSPI_SPI_HOST == SPI3_HOST ? FSPI : HSPI);
#else
static SPIClass sdBus(HSPI);
#endif

static void closeSD() {
  clip.close();
  if(sdMounted) SD.end();
  sdBus.end();
  sdMounted=false;
}
static bool alloc() {
  if (!canvas) canvas=(uint16_t*)heap_caps_calloc(Size*Size,sizeof(uint16_t),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return canvas != nullptr;
}
static void release() { free(canvas); canvas=nullptr; }
static void clear() { memset(canvas,0,Size*Size*sizeof(uint16_t)); }
static void rect(int x,int y,int w,int h,uint16_t c) {
  for (int j=max(0,y);j<min(Size,y+h);++j)
    for (int i=max(0,x);i<min(Size,x+w);++i) canvas[j*Size+i]=c;
}
// Compact original 5x7 uppercase type, scaled to the AMOLED.
static const uint8_t font[][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,14},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};
static void label(const char *s,int y,int scale,uint16_t c) {
  int x=(Size-(int(strlen(s))*6-1)*scale)/2;
  for (;*s;++s,x+=6*scale) {
    int k=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':-1;
    if(k<0) continue;
    for(int j=0;j<7;++j) for(int i=0;i<5;++i)
      if(font[k][j]&(16>>i)) rect(x+i*scale,y+j*scale,scale,scale,c);
  }
}
static void scanCard(bool forBoot=false) {
  if(sdMounted) closeSD();
  scanned=true; sdReady=clipReady=fileFound=false; capacity=0;
  const uint32_t rates[]={10000000,4000000,1000000};
  for(uint32_t hz:rates) {
    pinMode(PIN_SD_CS,OUTPUT); digitalWrite(PIN_SD_CS,HIGH);
    delay(12);
    sdBus.begin(PIN_SD_SCLK,PIN_SD_MISO,PIN_SD_MOSI,PIN_SD_CS);
    sdMounted=SD.begin(PIN_SD_CS,sdBus,hz,"/sd",5,false);
    if(sdMounted && SD.cardType()!=CARD_NONE && SD.cardSize()) {
      sdReady=true;
      capacity=(unsigned)(SD.cardSize()/(1024ULL*1024));
      fileFound=SD.exists("/boot.raw");
      if(fileFound) {
        File f=SD.open("/boot.raw",FILE_READ);
        if(f && !f.isDirectory()) {
          size_t n=f.size();
          clipReady=n>=ClipBytes && n<=60u*ClipBytes && n%ClipBytes==0;
        }
        f.close();
      }
      Serial.printf("SD: %u MiB at %u Hz | boot.raw: %s\n",capacity,(unsigned)hz,
                    clipReady?"OK":fileFound?"invalid":"absent");
      if(!forBoot || !clipReady) closeSD();
      return;
    }
    Serial.printf("SD: mount failed at %u Hz (CS38 MOSI39 MISO40 CLK41)\n",(unsigned)hz);
    closeSD();
  }
}
void init() {
  Preferences p;
  if (p.begin("starheart",true)) {
    if(p.getBytesLength("settings")==sizeof(settings)) p.getBytes("settings",&settings,sizeof(settings));
    p.end();
  }
  if(settings.brightness>4 || settings.sleep>3 || settings.color>4 ||
     settings.vibration>1 || settings.boot>2) settings=Settings{};
  saved=settings;
  // Defer optional card access until requested, except for Auto boot.
  if(settings.boot==0) scanCard(true);
}
void apply(EyeConfig &cfg) {
  static const int levels[]={64,115,166,217,255}, timers[]={15,45,120,300};

  cfg.brightness=levels[settings.brightness]; cfg.sleepAfter_s=timers[settings.sleep];
  cfg.colIris=colors[settings.color];
}
bool enabled() { return booting || canvas!=nullptr; }
bool menu() { return inMenu; }
bool enter() {
  if(!alloc()) return false;
  inMenu=true; buttonFocus=false; item=0; redraw=true; return true;
}
void leave() {
  if(memcmp(&settings,&saved,sizeof(settings))) {
    Preferences p;
    if(p.begin("starheart",false)) {
      if(p.putBytes("settings",&settings,sizeof(settings))==sizeof(settings)) saved=settings;
      p.end();
    }
  }
  inMenu=false; release();
}
bool dirty() { return redraw; }
// Four touch pages. BOOT/serial can still focus every control independently.
static const int pages[]={0,1,1,2,2,3,3};
static void focus(unsigned n) {
  item=n; redraw=true;
  if(item==5) scanCard();
}
bool action(Action a) {
  if(a==Action::Back)return true;
  buttonFocus=true;
  if(a==Action::Next) focus((item+1)%7);
  else switch(item) {
    case 0: settings.color=(settings.color+1)%5;break;
    case 1: settings.brightness=(settings.brightness+1)%5;break;
    case 2: settings.sleep=(settings.sleep+1)%4;break;
    case 3: settings.vibration^=1;break;
    case 4: settings.boot=(settings.boot+1)%3;break;
    case 5: scanCard();break;
    case 6: return true;
  }
  redraw=true;return false;
}
bool gesture(int x,int y,int endX,int endY) {
  int dx=endX-x,dy=endY-y,page=pages[item];
  x-=Offset;y-=Offset;
  buttonFocus=false;redraw=true;
  bool swipe=abs(dx)>=48 && abs(dx)>abs(dy);
  if(swipe || (abs(dx)<25 && abs(dy)<25 && y>=-10 && y<59 && (x<61 || x>=259))) {
    int direction=swipe?(dx<0?1:-1):(x<61?-1:1);
    const unsigned start[]={0,1,3,5};
    focus(start[(page+direction+4)%4]);return false;
  }
  if(abs(dx)>30 || abs(dy)>30)return false;
  if(y>=251 && y<=327 && x>=73 && x<=247)return true;
  if(x<0 || x>=320)return false;
  if(page==0 && y>=167 && y<=240) settings.color=x/64;
  if(page==1) {
    if(y>=83 && y<148) {settings.brightness=x/64;item=1;}
    if(y>=181 && y<245) {settings.sleep=x/80;item=2;}
  }
  if(page==2) {
    if(y>=63 && y<142) {settings.vibration^=1;item=3;}
    if(y>=181 && y<245) {settings.boot=x*3/320;item=4;}
  }
  if(page==3 && y>=160 && y<245)focus(5);
  return false;
}
static void pill(int x,int y,int w,int h,uint16_t color) {
  float r=h*.5f;
  for(int j=0;j<h;++j) {
    float dy=j+.5f-r;
    int pad=(int)(r-sqrtf(r*r-dy*dy)+.5f);
    rect(x+pad,y+j,w-2*pad,1,color);
  }
}
static void textAt(int cx,int cy,const char *s,uint16_t color,int scale=2) {
  int x=cx-((int)strlen(s)*6-1)*scale/2;
  for(;*s;++s,x+=6*scale) {
    int k=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':-1;
    if(k<0)continue;
    for(int j=0;j<7;++j)for(int i=0;i<5;++i)
      if(font[k][j]&(16>>i))rect(x+i*scale,cy-7*scale/2+j*scale,scale,scale,color);
  }
}
static void choices(int y,const char *const *names,int count,int selected) {
  for(int i=0;i<count;++i) {
    int left=i*320/count,right=(i+1)*320/count;
    pill(left+2,y,right-left-4,48,i==selected?0x351B:0x10E5);
    textAt((left+right)/2,y+24,names[i],i==selected?0:Ink);
  }
}
void paintMenu() {
  clear();redraw=false;
  int page=pages[item];
  const char *titles[]={"EYES","DISPLAY","DEVICE","SD CARD"};
  const char *names[]={"SAPPHIRE","ICE BLUE","VIOLET","JADE","CHERRY"};
  const char *levels[]={"25","45","65","85","100"};
  const char *times[]={"15S","45S","2M","5M"};
  const char *boots[]={"AUTO","INTRO","OFF"};
  label(titles[page],10,3,Ink);
  for(int i=0;i<4;++i)pill(126+i*18,42,12,6,i==page?Blue:0x2988);
  for(int side:{-1,1}) {
    int cx=160+side*132;
    pill(cx-22,2,44,44,0x10E5);
    for(int j=-9;j<=9;++j)rect(cx+side*(4-abs(j))-2,24+j,5,2,Ink);
  }
  if(page==0) {
    for(int side:{-1,1}) {
      int cx=160+side*40;
      pill(cx-37,62,74,74,colors[settings.color]);
      pill(cx-20-side*9,82,40,40,0);
    }
    label(names[settings.color],148,2,Ink);
    for(int i=0;i<5;++i) {
      int x=i*64;
      if(settings.color==i) {pill(x+3,177,58,58,Ink);pill(x+6,180,52,52,0);}
      pill(x+10,184,44,44,colors[i]);
    }
  } else if(page==1) {
    label("BRIGHTNESS",64,2,item==1?Blue:Ink);choices(91,levels,5,settings.brightness);
    label("SLEEP AFTER",164,2,item==2?Blue:Ink);choices(190,times,4,settings.sleep);
  } else if(page==2) {
    pill(4,70,312,64,0x10E5);
    textAt(88,102,"VIBRATION",item==3?Blue:Ink);
    pill(213,81,86,42,settings.vibration?0x0472:0x31C8);
    pill(settings.vibration?260:218,86,32,32,Ink);
    label("BOOT",164,2,item==4?Blue:Ink);choices(190,boots,3,settings.boot);
  } else {
    char info[28];
    if(sdReady)snprintf(info,sizeof(info),"%u MIB",capacity);
    else snprintf(info,sizeof(info),"%s",scanned?"MOUNT FAILED":"SCAN CARD");
    label(info,85,3,sdReady?0x56D5:0xFC88);
    label(sdReady?(clipReady?"BOOT FILE OK":fileFound?"INVALID BOOT FILE":"NO BOOT FILE"):"CHECK CARD AND FAT32",130,2,Ink);
    pill(46,170,228,62,0x10E5);textAt(160,201,"RESCAN",Blue,3);
  }
  pill(77,258,166,60,buttonFocus&&item==6?Blue:0x1949);
  textAt(160,288,"DONE",buttonFocus&&item==6?0:Ink,3);
  if(buttonFocus && item!=6) {
    int y[]={205,115,214,102,214,201};
    rect(0,y[item]-13,3,26,0xFFFF);
  }
}
bool beginBoot() {
  if(settings.boot==2) { if(sdMounted) closeSD(); return false; }
  booting=true; lastFrame=-1; clipFrames=0;
  EyeConfig cfg; apply(cfg); intro.reset(cfg);
  if(settings.boot==0 && clipReady && sdMounted && alloc()) {
    clear();
    clip=SD.open("/boot.raw",FILE_READ);
    if(clip) {
      size_t n=clip.size();
      if(n>=ClipBytes && n<=60u*ClipBytes && !(n%ClipBytes)) clipFrames=n/ClipBytes;
    }
  }
  if(!clipFrames && sdMounted) closeSD();
  return true;
}
bool builtInBoot() { return booting && !clipFrames; }
bool bootFrame(uint32_t elapsed,Rect &area) {
  area={Offset,Offset,Offset+Size-1,Offset+Size-1};
  if(!booting) return false;
  if(clipFrames) {
    int f=elapsed*15/1000; // ~15 fps; skip missed frames rather than lengthen boot
    if(f>=int(clipFrames)) return false;
    if(f==lastFrame) { area={0,0,-1,-1}; return true; }
    lastFrame=f;
    bool ok=clip.seek(f*ClipBytes);
    for(int y=0;y<Clip && ok;++y)
      ok=clip.read((uint8_t*)(canvas+(48+y)*Size+48),Clip*2)==Clip*2;
    if(ok) { area={Offset+48,Offset+48,Offset+271,Offset+271}; return true; }
    closeSD(); clipFrames=0; lastFrame=-1; clear();
    // Display stays usable even if an SD read fails.
    return false;
  }
  return intro.frame(elapsed,area);
}
void endBoot() {
  if(sdMounted) closeSD();
  clipFrames=0; booting=false; release();
}
void renderRow(int y,int x0,int x1,uint16_t *out,int step) {
  if(booting && !clipFrames) { intro.renderRow(y,x0,x1,out,step); return; }
  for(int x=x0;x<=x1;++x,out+=step)
    *out=(canvas && x>=Offset && x<Offset+Size && y>=Offset && y<Offset+Size)
        ?canvas[(y-Offset)*Size+x-Offset]:0;
}
}
