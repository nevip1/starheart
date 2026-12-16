#include "ui.h"
#include "board.h"
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>

namespace ui {
Settings settings;
static Settings saved;
static uint16_t *canvas = nullptr;
static constexpr int Size=320, Offset=(466-Size)/2;
static constexpr int Clip=224, ClipBytes=Clip*Clip*2;
static constexpr uint16_t Ink=0xE71F, Blue=0x54BF, Quiet=0x7BEF, Panel=0x0843;
static bool inMenu=false, redraw=false, sdReady=false, clipReady=false, sdMounted=false;
static bool booting=false;
static unsigned item=0, clipFrames=0;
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
static uint16_t fade(uint16_t c,float a) {
  a=fminf(1,fmaxf(0,a));
  return (uint16_t(lroundf((c>>11)*a))<<11) |
         (uint16_t(lroundf(((c>>5)&63)*a))<<5) | uint16_t(lroundf((c&31)*a));
}
void init() {
  Preferences p;
  if (p.begin("starheart",true)) {
    if(p.getBytesLength("settings")==sizeof(settings)) p.getBytes("settings",&settings,sizeof(settings));
    p.end();
  }
  if(settings.brightness>4 || settings.sleep>3 || settings.color>3 ||
     settings.vibration>1 || settings.boot>2) settings=Settings{};
  saved=settings;
  sdBus.begin(PIN_SD_SCLK,PIN_SD_MISO,PIN_SD_MOSI,PIN_SD_CS);
  sdMounted=sdReady=SD.begin(PIN_SD_CS,sdBus,20000000);
  if(sdReady) {
    File f=SD.open("/boot.raw",FILE_READ);
    if(f && !f.isDirectory()) {
      size_t n=f.size();
      clipReady=n>=ClipBytes && n<=60u*ClipBytes && n%ClipBytes==0;
    }
    f.close();
  }
  Serial.printf("SD: %s | boot.raw: %s\n",sdReady?"OK":"not available",clipReady?"OK":"built-in");
  // No card access during normal eye animations.
  if(!clipReady || settings.boot!=0) closeSD();
}
void apply(EyeConfig &cfg) {
  static const int levels[]={64,115,166,217,255}, timers[]={15,45,120,300};
  static const uint16_t colors[]={0x11D5,0x24BF,0x781F,0x04D1};
  cfg.brightness=levels[settings.brightness]; cfg.sleepAfter_s=timers[settings.sleep];
  cfg.colIris=colors[settings.color];
}
bool enabled() { return canvas!=nullptr; }
bool menu() { return inMenu; }
bool enter() {
  if(!alloc()) return false;
  inMenu=true; item=0; redraw=true; return true;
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
bool action(Action a) {
  if(a==Action::Back) return true;
  if(a==Action::Next) item=(item+1)%7;
  else switch(item) {
    case 0: settings.brightness=(settings.brightness+1)%5; break;
    case 1: settings.sleep=(settings.sleep+1)%4; break;
    case 2: settings.color=(settings.color+1)%4; break;
    case 3: settings.vibration^=1; break;
    case 4: settings.boot=(settings.boot+1)%3; break;
    case 5: break;
    case 6: return true;
  }
  redraw=true; return false;
}
void paintMenu() {
  clear(); redraw=false;
  static const char *titles[]={"BRIGHTNESS","SLEEP TIMER","EYE COLOR","VIBRATION","BOOT STYLE","SD CARD","EXIT"};
  static const char *bright[]={"25","45","65","85","100"};
  static const char *sleep[]={"15 SEC","45 SEC","2 MIN","5 MIN"};
  static const char *color[]={"SAPPHIRE","ICE BLUE","VIOLET","JADE"};
  static const char *boot[]={"AUTO","BUILT IN","OFF"};
  const char *value="";
  switch(item) {
    case 0: value=bright[settings.brightness]; break;
    case 1: value=sleep[settings.sleep]; break;
    case 2: value=color[settings.color]; break;
    case 3: value=settings.vibration?"ON":"OFF"; break;
    case 4: value=boot[settings.boot]; break;
    case 5: value=sdReady?"READY":"NO CARD"; break;
    case 6: value="SAVE"; break;
  }
  label("SETTINGS",29,3,Ink);
  for(unsigned i=0;i<7;++i) rect(99+i*18,64,14,3,i==item?Blue:Panel);
  label(titles[item],104,3,Quiet);
  label(value,151,4,Ink);
  if(item==0) label("PERCENT",188,2,Quiet);
  if(item==2) { EyeConfig cfg; apply(cfg); rect(136,190,48,8,cfg.colIris); }
  if(item==5) label(clipReady?"BOOT FILE OK":"NO BOOT FILE",190,2,Quiet);
  rect(34,226,252,1,Panel);
  label("LEFT NEXT  RIGHT SELECT",241,2,Blue);
  label("BOOT TAP NEXT HOLD SELECT",266,1,Quiet);
  label("BOTTOM TAP TO EXIT",286,1,Quiet);
}
bool beginBoot() {
  if(settings.boot==2 || !alloc()) { if(sdMounted) closeSD(); return false; }
  clear(); booting=true; lastFrame=-1;
  if(settings.boot==0 && clipReady && sdMounted) {
    clip=SD.open("/boot.raw",FILE_READ);
    if(clip) {
      size_t n=clip.size();
      if(n>=ClipBytes && n<=60u*ClipBytes && !(n%ClipBytes)) clipFrames=n/ClipBytes;
    }
    if(!clipFrames) closeSD();
  }
  return true;
}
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
  if(elapsed>=1150) return false;
  int f=elapsed/32;
  if(f==lastFrame) { area={0,0,-1,-1}; return true; }
  lastFrame=f;
  clear();
  float t=elapsed/1150.f, appear=fminf(1,t*5), scale=.65f+.35f*sinf(appear*1.570796f);
  float fadeOut=fminf(1,(1-t)*7);
  float r=66*scale, turn=(1-appear)*.7f, cs=cosf(turn), sn=sinf(turn);
  // Rotating four-point light, antialiased edge from a signed radial boundary.
  for(int y=47;y<205;++y) for(int x=81;x<239;++x) {
    float xx=x-159.5f, yy=y-125.5f;
    float u=fabsf(xx*cs-yy*sn), v=fabsf(xx*sn+yy*cs);
    float d=(r-u-v-1.6f*fminf(u,v))*.8f;
    if(d>-.8f) {
      float a=fminf(1,d+.8f)*appear*fadeOut;
      canvas[y*Size+x]=fade(v+u<r*.42f?Ink:Blue,a);
    }
  }
  label("STARHEART",230,4,fade(Ink,appear*fadeOut));
  rect(110,274,int(100*t),2,fade(Blue,fadeOut));
  return true;
}
void endBoot() {
  if(sdMounted) closeSD();
  clipFrames=0; booting=false; release();
}
void renderRow(int y,int x0,int x1,uint16_t *out,int step) {
  for(int x=x0;x<=x1;++x,out+=step)
    *out=(canvas && x>=Offset && x<Offset+Size && y>=Offset && y<Offset+Size)
        ?canvas[(y-Offset)*Size+x-Offset]:0;
}
}
