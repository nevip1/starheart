#include "compass.h"
#include "ui.h"
#include "cloud.h"
#include "setup_qr.h"
#include "boot_intro.h"
#include "board.h"
#include <Arduino.h>
#include <Preferences.h>
#include <driver/spi_master.h>
#include <driver/sdspi_host.h>
#include <driver/gpio.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <initializer_list>

namespace ui {
Settings settings;
Pack imported;
static Calendar date,draft;
static int field=-1;
static bool pendingTime=false,clockError=false;
bool takeTime(Calendar &out){
  if(!pendingTime)return false;
  out=draft;pendingTime=false;return true;
}


static Settings saved;
static uint16_t *canvas = nullptr;
static constexpr int Size=320, Offset=(466-Size)/2;
static constexpr uint16_t cream=0xEEFB;
static constexpr uint16_t Ink=0xE71F, Blue=0x54BF, Quiet=0x7BEF, Panel=0x0843;
static bool inMenu=false, redraw=false, sdReady=false;
static bool booting=false;
static BootIntro intro;
static unsigned item=0;
enum class View {Home,Detail,Live,Lock,Power,Cloud};
static View view=View::Home;
static Request request=Request::None;
static unsigned preferred=5;
static float axis[3],spin;
static bool motionOK,touchOK;
void favorite(unsigned color){preferred=color;}
bool dashboard(){return inMenu&&view==View::Live;}
void telemetry(bool ok,bool touch,float x,float y,float z,float rate){
  motionOK=ok;touchOK=touch;axis[0]=x;axis[1]=y;axis[2]=z;spin=rate;redraw=true;
}
Request takeRequest(){Request r=request;request=Request::None;return r;}
void timeResult(bool ok){clockError=!ok;if(ok)field=-1;redraw=true;}
static void editField(int dir){
  int *values[]={&draft.year,&draft.month,&draft.day,&draft.hour,&draft.minute};
  int lo[]={2025,1,1,0,0},hi[]={2099,12,31,23,59};
  Calendar limit=draft;limit.day=31;
  while(limit.day>28&&!limit.valid())--limit.day;
  hi[2]=limit.day;
  int &v=*values[field];v+=dir;
  if(v<lo[field])v=hi[field];
  if(v>hi[field])v=lo[field];
  while(draft.day>28&&!draft.valid())--draft.day;
}
void showClock(Calendar value){date=value;if(inMenu&&item>=7)redraw=true;}
static void setGain(int shift,unsigned index){
  settings.reserved=(settings.reserved&~(3<<shift))|(((index+2)%3)<<shift);
}
static const uint16_t colors[]={0x11D5,0x24BF,0x781F,0x04D1,0xC8C2};
static unsigned capacity=0;
static bool buttonFocus=false;
static const char *status="SCAN CARD";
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
static void scanCard() {
  sdReady=false; capacity=0;
  // The AMOLED owns its QSPI controller. Never reset or free that bus.
  #ifdef ESP32QSPI_SPI_HOST
  constexpr auto bus=ESP32QSPI_SPI_HOST==SPI3_HOST?SPI2_HOST:SPI3_HOST;
  #else
  constexpr auto bus=SPI3_HOST;
  #endif
  spi_bus_config_t pins={};
  pins.mosi_io_num=PIN_SD_MOSI; pins.miso_io_num=PIN_SD_MISO;
  pins.sclk_io_num=PIN_SD_SCLK; pins.quadwp_io_num=-1; pins.quadhd_io_num=-1;
  pins.data4_io_num=pins.data5_io_num=pins.data6_io_num=pins.data7_io_num=-1;
  pins.max_transfer_sz=4096;
  gpio_set_pull_mode((gpio_num_t)PIN_SD_CS,GPIO_PULLUP_ONLY);
  gpio_set_pull_mode((gpio_num_t)PIN_SD_MISO,GPIO_PULLUP_ONLY);
  esp_err_t err=spi_bus_initialize(bus,&pins,SPI_DMA_CH_AUTO);
  if(err!=ESP_OK) {
    status="SPI BUS ERROR";
    Serial.printf("SD bus %d: %s\n",int(bus),esp_err_to_name(err));return;
  }
  sdmmc_host_t host=SDSPI_HOST_DEFAULT();
  host.slot=bus;host.max_freq_khz=4000;
  sdspi_device_config_t dev=SDSPI_DEVICE_CONFIG_DEFAULT();
  dev.host_id=bus; dev.gpio_cs=(gpio_num_t)PIN_SD_CS;
  esp_vfs_fat_sdmmc_mount_config_t opts={};
  opts.format_if_mount_failed=false;opts.max_files=3;
  sdmmc_card_t *card=nullptr;
  delay(60);
  err=esp_vfs_fat_sdspi_mount("/sd",&host,&dev,&opts,&card);
  Serial.printf("SD SDSPI bus %d: %s (0x%x)\n",int(bus),esp_err_to_name(err),unsigned(err));
  if(err==ESP_OK) {
    capacity=unsigned(uint64_t(card->csd.capacity)*card->csd.sector_size/1048576);
    sdReady=true;status="CARD READY";
    FILE *file=fopen("/sd/eyes.txt","r");
    if(file){
      if(imported.load(file)){
        status="CLIP LOADED";
        Preferences prefs;
        if(prefs.begin("starheart",false)){
          if(prefs.putBytes("clip",&imported,sizeof imported)!=sizeof imported)status="SESSION ONLY";
          prefs.end();
        }else status="SESSION ONLY";
      }else status="INVALID CLIP";
      fclose(file);
    }
    Serial.printf("SD: %u MiB\n",capacity);
    err=esp_vfs_fat_sdcard_unmount("/sd",card);
    if(err!=ESP_OK) { Serial.printf("SD unmount: %s\n",esp_err_to_name(err));return; }
  } else {
    status=err==ESP_ERR_TIMEOUT?"CARD TIMEOUT":err==ESP_FAIL?"CHECK FAT32":"CARD ERROR";
  }
  spi_bus_free(bus);
}
void init() {
  Preferences p;
  if (p.begin("starheart",true)) {
    if(p.getBytesLength("clip")==sizeof imported){
      p.getBytes("clip",&imported,sizeof imported);
      if(imported.count>48)imported=Pack{};
    }
    if(p.getBytesLength("settings")==sizeof(settings)) p.getBytes("settings",&settings,sizeof(settings));
    p.end();
  }
  if(settings.brightness>4 || settings.sleep>3 || settings.color>4 ||
     settings.vibration>1) settings=Settings{};
  saved=settings;

}
void apply(EyeConfig &cfg) {
  static const int levels[]={64,115,166,217,255}, timers[]={15,45,120,300};

  cfg.brightness=levels[settings.brightness]; cfg.sleepAfter_s=timers[settings.sleep];
  cfg.colIris=colors[settings.color]; cfg.colWhite=settings.color==4?cream:0;
  cloud::colors(cfg.colIris,cfg.colWhite);
}
bool enabled() { return booting || canvas!=nullptr; }
bool menu() { return inMenu; }
static Compass compass;
static bool guiding=false,offline=false;
static FlatGuide flat;
static bool learning=false;
bool learningFlat(){return learning;}
static void toggleFlat(){
  if(settings.reserved&64)settings.reserved&=~64;
  else{flat={};learning=true;offline=false;}
  redraw=true;
}
void flatSample(bool ok,float x,float y,float z,float dt){
  int before=int(flat.held*20);
  if(offline==ok)redraw=true;
  offline=!ok;
  if(flat.sample(ok,x,y,z,dt,settings.reserved)){learning=false;redraw=true;}
  if(before!=int(flat.held*20))redraw=true;
}
static int result=0;
bool calibrating(){return guiding;}
static void startGuide(){
  compass=Compass{};guiding=true;offline=false;result=0;redraw=true;
}
bool gravity(bool ok,float x,float y,float z,float dt,float &ux,float &uy,float &hand){
  if(!guiding)return false;
  int tick=int(compass.held*20);
  if(offline==ok)redraw=true;
  offline=!ok;
  if(!ok)compass.resetHold();
  else if(compass.sample(x,y,z,dt)){
    compass.axes(ux,uy,hand);return true;
  }
  if(tick!=int(compass.held*20))redraw=true;
  return false;
}
void calibrationDone(bool saved){guiding=false;result=saved?1:-1;redraw=true;}
bool enter() {
  learning=false;guiding=false;result=0;
  if(!alloc()) return false;
  view=View::Home;request=Request::None;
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
  inMenu=false; guiding=false; release();
}
static cloud::Screen displayed;
static bool removing=false;
static int setupPage=0,pairPage=0;
bool dirty() {
  if(view==View::Cloud){
    auto now=cloud::screen();
    if(memcmp(&now,&displayed,sizeof now)!=0)return true;
  }
  return redraw;
}
// Six touch pages. BOOT/serial can still focus every control independently.
static const int pages[]={0,1,1,2,3,4,4,5,5,5};
static void focus(unsigned n) {
  item=n; result=0; redraw=true;
  if(item==3) scanCard();
}
bool action(Action a) {
  if(learning){learning=false;redraw=true;return false;}
  if(field>=0){field=-1;redraw=true;return false;}
  if(guiding){guiding=false;redraw=true;return false;}
  if(view==View::Cloud){
    if(displayed.busy)return false;
    cloud::send(cloud::Cancel);view=View::Home;redraw=true;return false;
  }
  if(a==Action::Back)return true;
  if(view!=View::Detail){view=View::Detail;focus(0);buttonFocus=true;return false;}
  buttonFocus=true;
  if(a==Action::Next) focus((item+1)%10);
  else switch(item) {
    case 0: cloud::localColor();settings.color=(settings.color+1)%5;break;
    case 1: settings.brightness=(settings.brightness+1)%5;break;
    case 2: settings.sleep=(settings.sleep+1)%4;break;
    case 3: scanCard();break;
    case 4: startGuide();break;
    case 5: case 6:{int shift=(item-5)*2;setGain(shift,(sensitivity(shift)+1)%3);break;}
    case 7:settings.reserved^=16;break;
    case 8:toggleFlat();break;
    case 9:return true;
  }
  redraw=true;return false;
}
// Counter-rotate the guide after each confirmed quarter turn.
static void guidePoint(int &x,int &y){
  int turns=compass.step-(compass.held>=.15f?0:1);
  for(int n=0;n<turns;n++){int old=x;x=y;y=319-old;}
}
bool gesture(int x,int y,int endX,int endY) {
  int dx=endX-x,dy=endY-y,page=pages[item];
  x-=Offset;y-=Offset;
  buttonFocus=false;redraw=true;
  if(view!=View::Detail){
    if(abs(dx)>28||abs(dy)>28||x<0||x>=320||y<0||y>=320)return false;
    if(view==View::Home){
      if(y>=263){
        if(x<160){view=View::Cloud;removing=false;return false;}
        return true;
      }
      int tile=(y/87)*3+x*3/320;
      const unsigned order[]={0,1,7,5,4,3};
      if(tile<6){view=View::Detail;focus(order[tile]);}
      else view=tile==6?View::Live:tile==7?View::Lock:View::Power;
    }else if(view==View::Cloud){
      if(displayed.busy)return false;
      if(displayed.portal){
        if(y>=274&&x>=212)cloud::send(cloud::Cancel);
        else if(y>=274&&x<108)setupPage=setupPage==2?int(displayed.phone):2;
        else setupPage=setupPage==0?1:0;
        return false;
      }
      if(displayed.pairing){
        if(y>=274&&x>=212)cloud::send(cloud::Cancel);
        else pairPage^=1;
        return false;
      }
      const bool menuRows=displayed.linked&&!removing&&!displayed.confirm;
      if(y>=257){
        if(removing)removing=false;
        else if(displayed.confirm||displayed.portal)cloud::send(cloud::Cancel);
        else view=View::Home;
      }else if(menuRows&&y>=196&&y<252){
        if(x>=160)removing=true;
        else cloud::send(cloud::Setup);
      }else if(menuRows&&y>=128&&y<188){
        if(displayed.update&&x>=160)cloud::send(cloud::Install);
        else if(!displayed.update||x<160)cloud::send(cloud::SyncNow);
      }else if(!menuRows&&y>=186&&y<247){
        if(removing){cloud::send(cloud::Forget);removing=false;}
        else if(displayed.confirm)cloud::send(cloud::Confirm);
        else if(!displayed.portal)cloud::send(cloud::Setup);
      }
    }else if(y>=257){view=View::Home;}
    else if(view!=View::Live&&y>=180&&y<247&&x>=35&&x<285){
      request=view==View::Power?Request::Off:Request::Pocket;return true;
    }
    return false;
  }
  if(learning){if(y>=248)learning=false;return false;}
  if(guiding){
    guidePoint(x,y);
    if(abs(dx)<30&&abs(dy)<30&&y>=248&&x>=55&&x<=265)guiding=false;
    return false;
  }
  if(field>=0){
    if(abs(dx)>30||abs(dy)>30)return false;
    clockError=false;
    if(y>=84&&y<180&&(x<90||x>=230))editField(x<90?-1:1);
    else if(y>=189&&y<250&&x>=45&&x<275){
      if(field<4)++field;else pendingTime=true;
    }else if(y>=256)field=-1;
    return false;
  }
  bool swipe=abs(dx)>=48 && abs(dx)>abs(dy);
  if(swipe || (abs(dx)<25 && abs(dy)<25 && y>=-10 && y<59 && (x<61 || x>=259))) {
    int direction=swipe?(dx<0?1:-1):(x<61?-1:1);
    const unsigned start[]={0,1,3,4,5,7};
    focus(start[(page+direction+6)%6]);return false;
  }
  if(abs(dx)>30 || abs(dy)>30)return false;
  if(y>=251&&y<320){
    if(x>=0&&x<152)view=View::Home;
    return x>=166&&x<320;
  }
  if(x<0 || x>=320)return false;
  if(page==0 && y>=167 && y<=240){cloud::localColor();settings.color=x/64;}
  if(page==1) {
    if(y>=83 && y<148) {settings.brightness=x/64;item=1;}
    if(y>=181 && y<245) {settings.sleep=x/80;item=2;}
  }
  if(page==4){
    if(y>=83&&y<148){setGain(0,x*3/320);item=5;}
    if(y>=181&&y<245){setGain(2,x*3/320);item=6;}
  }
  if(page==5){
    if(y>=53&&y<115){
      draft=date.valid()?date:Calendar{2026,1,1,12,0};field=0;clockError=false;
    }
    if(y>=116&&y<174){settings.reserved^=16;item=7;}
    if(y>=182&&y<245){toggleFlat();item=8;}
  }
  if(page==3 && y>=160 && y<245)startGuide();
  if(page==2 && y>=160 && y<245)focus(3);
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
    if(*s=='.')rect(x+2*scale,cy+2*scale,scale,scale,color);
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
static void paintGuide(){
  static const char *titles[]={"USB DOWN","USB RIGHT","USB UP","USB LEFT","USB DOWN"};
  int step=compass.step;
  textAt(160,20,titles[step],Ink,3);
  for(int j=0;j<5;j++)pill(101+j*25,46,18,6,j<step?0x56D5:j==step?Blue:0x1949);
  for(int j=0;j<64;j++){
    float a=j*.09817477f;
    pill(157+int(74*sinf(a)),137-int(74*cosf(a)),6,6,j<compass.held*80?0x56D5:0x1949);
  }
  int dx[]={0,1,0,-1,0},dy[]={1,0,-1,0,1};
  for(int side:{-1,1}){
    int cx=160+side*23;
    pill(cx-21,116,42,48,colors[settings.color]);
    pill(cx-11+dx[step]*8-side*3,129+dy[step]*9,22,22,settings.color==4?cream:0);
  }
  for(int k=-10;k<=10;k++){
    int d=64-abs(k);
    pill(157+d*dx[step]+k*dy[step],137+d*dy[step]-k*dx[step],6,6,Ink);
  }
  textAt(160,235,offline?"CHECK SENSOR":compass.held>0?"HOLD STILL":step?"TURN THE STAR":"FACE SCREEN TO YOU",offline?0xFC88:Blue);
  pill(71,260,178,54,0x1949);textAt(160,287,"CANCEL",Ink);
}
static void disc(int x,int y,int r,uint16_t c){pill(x-r,y-r,2*r,2*r,c);}
static void glyph(int id,int x,int y,uint16_t c,uint16_t bg){
  auto dot=[&](int a,int b,int r){disc(x+a,y+b,r,c);};
  switch(id){
    case 0:for(int d:{-1,1}){dot(12*d,0,11);disc(x+9*d,y,6,bg);}break;
    case 1:dot(0,0,10);for(int i=0;i<8;i++)dot(17*cosf(i*.7854f),17*sinf(i*.7854f),2);break;
    case 2:dot(-2,0,16);disc(x+5,y-6,14,bg);dot(12,-7,3);break;
    case 3:for(int i=-2;i<=2;i++){int h=17-5*abs(i);rect(x+8*i-2,y-h,4,h*2,c);}break;
    case 4:dot(0,0,17);disc(x,y,14,bg);dot(0,0,5);for(int d:{-1,1}){dot(d*16,0,3);dot(0,d*16,3);}break;
    case 5:rect(x-13,y-10,26,25,c);rect(x-6,y-16,19,7,c);
      for(int i=0;i<3;i++)rect(x-3+5*i,y-13,3,10,bg);break;
    case 6:for(int i=-2;i<=2;i++)dot(i*8,(i*i-2)*4,4);break;
    case 7:dot(0,-5,12);disc(x,y-5,8,bg);rect(x-15,y-3,30,19,c);disc(x,y+5,3,bg);break;
    case 8:dot(0,1,16);disc(x,y+1,12,bg);rect(x-7,y-17,14,12,bg);rect(x-2,y-18,4,18,c);break;
  }
}
static void paintHub(){
  const char *names[]={"EYES","DISPLAY","CLOCK","FEEL","ALIGN","SD CARD","LIVE","POCKET","OFF"};
  const uint16_t tint[]={0x6D5F,0xFEC9,0xB49F,0x62FF,0x57CD,0xFCF4,0x47F7,0x95BE,0xFAF0};
  for(int i=0;i<9;i++){
    int x=53+(i%3)*107,y=27+i/3*87;
    uint16_t bg=(tint[i]>>3)&0x18E3;
    disc(x,y,25,bg);glyph(i,x,y,tint[i],bg);
    textAt(x,y+39,names[i],Ink);
  }
  pill(20,267,134,50,0x1930);textAt(87,292,"WIFI",0x6DDF);
  pill(166,267,134,50,0x1930);textAt(233,292,"DONE",Ink);
}
static void paintSetup(const cloud::Screen& s){
  if(setupPage==2){
    textAt(160,28,"MANUAL SETUP",Ink,3);
    textAt(160,79,"NETWORK",Quiet);
    textAt(160,106,s.title,Ink,3);
    textAt(160,148,"PASSWORD",Quiet);
    textAt(160,177,s.line,0x67FF,3);
    textAt(160,219,"OPEN IN BROWSER",Quiet);
    textAt(160,246,s.detail,Ink,3);
  }else{
    textAt(160,13,setupPage?"2  OPEN SETUP":"1  JOIN WIFI",0x67FF);
    char payload[80];
    if(setupPage)snprintf(payload,sizeof payload,"http://%s/",s.detail);
    else snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",s.title,s.line);
    SetupQR qr;
    if(qr.encode(payload)){
      // Six pixels per module, full four-module white border on each side.
      rect(49,27,222,222,0xffff);
      for(int y=0;y<29;y++)for(int x=0;x<29;x++)
        if(qr.pixels[y][x])rect(73+6*x,51+6*y,6,6,0);
    }else textAt(160,150,"TAP MANUAL",Ink);
    textAt(160,262,setupPage?s.detail:s.title,Ink);
  }
  pill(0,276,104,44,0x1930);textAt(52,298,setupPage==2?"QR":"MANUAL",Ink);
  pill(108,276,100,44,Blue);textAt(158,298,setupPage?"WIFI":"NEXT",0);
  pill(212,276,108,44,0x1930);textAt(266,298,"CANCEL",Ink);
}
static void paintPairing(const cloud::Screen& s){
  if(pairPage){
    textAt(160,28,"LINK YOUR STAR",Ink,3);
    textAt(160,78,"SIGN IN AT",Quiet);
    textAt(160,104,"STAR.NEVIP.DEV",0x67FF,3);
    textAt(160,146,"TAP LINK A STAR",Quiet);
    textAt(160,174,"ENTER THIS CODE",Quiet);
    textAt(160,226,s.title,Ink,5);
  }else{
    textAt(160,13,"3  SCAN OR ENTER CODE",0x67FF);
    SetupQR qr;
    if(qr.encode(s.detail)){
      rect(49,27,222,222,0xffff);
      for(int y=0;y<29;y++)for(int x=0;x<29;x++)
        if(qr.pixels[y][x])rect(73+6*x,51+6*y,6,6,0);
    }
    textAt(160,262,s.title,Ink,3);
  }
  pill(0,276,208,44,0x1930);textAt(104,298,pairPage?"SHOW QR":"BIG CODE",Ink);
  pill(212,276,108,44,0x1930);textAt(266,298,"CANCEL",Ink);
}
static void paintCloud(){
  auto next=cloud::screen();
  if(next.pairing&&!displayed.pairing)pairPage=0;
  if(next.portal&&(!displayed.portal||next.phone!=displayed.phone))setupPage=next.phone?1:0;
  displayed=next;
  if(displayed.portal){paintSetup(displayed);return;}
  if(displayed.pairing){paintPairing(displayed);return;}
  const auto& s=displayed;
  textAt(160,25,removing?"FORGET WIFI":s.title,Ink,3);
  textAt(160,73,removing?"REMOVE LOCAL LINK":s.line,0x67FF);
  const bool menuRows=s.linked&&!removing&&!s.confirm&&!s.busy;
  if(removing)textAt(160,127,"AND WIFI PASSWORD",Quiet);
  else textAt(160,menuRows?105:128,s.detail,Ink);
  if(s.busy)return;
  if(menuRows){
    if(s.update){
      char label[22];snprintf(label,sizeof label,"INSTALL %d",s.update);
      pill(10,128,144,60,0x57CD);textAt(82,158,"SYNC",0);
      pill(166,128,144,60,0x57CD);textAt(238,158,label,0);
    }else{pill(10,128,300,60,0x57CD);textAt(160,158,"SYNC NOW",0,3);}
    pill(10,196,144,56,Blue);textAt(82,224,"SET UP",0);
    pill(166,196,144,56,0x1930);textAt(238,224,"FORGET",0xFAF0);
  }else if(removing||s.confirm||!s.linked){
    pill(35,186,250,60,removing?0xFAF0:Blue);
    textAt(160,216,removing?"FORGET":s.confirm?"CONFIRM":"SET UP",0,3);
  }
  pill(70,262,180,54,0x1949);
  textAt(160,289,(removing||s.portal||s.confirm)?"CANCEL":"BACK",Ink);
}
static void paintUtility(){
  bool off=view==View::Power;
  if(view==View::Live){
    textAt(160,19,"LIVE MOTION",Ink,3);
    textAt(80,52,motionOK?"IMU OK":"IMU LOST",motionOK?0x57CD:0xFAF0);
    textAt(235,52,touchOK?"TOUCH OK":"TOUCH LOST",touchOK?0x57CD:0xFAF0);
    for(int k=0;k<3;k++){
      int y=88+k*44;
      textAt(19,y,k==0?"X":k==1?"Y":"Z",Ink);
      pill(44,y-6,176,12,0x1949);
      rect(131,y-11,2,22,Quiet);
      if(!motionOK)continue;
      int n=int(fmaxf(-82,fminf(82,axis[k]*70)));
      disc(132+n,y,8,k==0?Blue:k==1?0x57CD:0xFCF4);
      char v[14];snprintf(v,sizeof v,"%d",int(fabsf(axis[k])*1000));
      textAt(270,y,v,Ink);if(axis[k]<0)rect(229,y-1,8,2,Ink);
    }
    char info[30];snprintf(info,sizeof info,"MG   SPIN %d DPS",int(fabsf(spin)));
    textAt(160,228,motionOK?info:"WAITING FOR IMU",Blue);
  }else{
    glyph(off?8:7,160,29,off?0xFAF0:Blue,0);
    textAt(160,81,off?"DEEP SLEEP":"POCKET",Ink,3);
    textAt(160,122,off?"BOOT TO WAKE":"SWIPE UP TWICE",Quiet);
    textAt(160,149,off?"OR CYCLE POWER":"OR HOLD BOOT",Ink);
    pill(35,181,250,62,off?0xFAF0:Blue);
    textAt(160,212,off?"POWER OFF":"LOCK",0,3);
  }
  pill(70,262,180,54,0x1949);textAt(160,289,"BACK",Ink);
}
void paintMenu() {
  clear();redraw=false;
  if(view==View::Home){paintHub();return;}
  if(view==View::Cloud){paintCloud();return;}
  if(view!=View::Detail){paintUtility();return;}
  if(learning){
    textAt(160,34,"FACE UP",Ink,4);
    textAt(160,95,"LAY FLAT ON TABLE",Ink);
    textAt(160,130,"SCREEN FACING UP",Ink);
    textAt(160,179,offline?"CHECK SENSOR":flat.held>0?"HOLD STILL":"WAITING",Blue);
    pill(40,203,240,14,0x1949);
    if(flat.held>.10f)pill(40,203,int(160*flat.held),14,0x57CD);
    pill(70,260,180,52,0x1949);textAt(160,286,"CANCEL",Ink);
    return;
  }
  if(guiding){paintGuide();return;}
  if(field>=0){
    const char *names[]={"YEAR","MONTH","DAY","HOUR","MINUTE"};
    int values[]={draft.year,draft.month,draft.day,draft.hour,draft.minute};
    textAt(160,28,clockError?"RTC ERROR":names[field],clockError?0xFC88:Ink,3);
    for(int i=0;i<5;i++)pill(101+25*i,56,18,6,i<=field?Blue:Panel);
    char digits[12];snprintf(digits,sizeof digits,"%02d",values[field]);
    textAt(160,131,digits,Ink,5);
    for(int x:{40,280}){pill(x-33,98,66,66,0x1949);rect(x-13,129,26,4,Blue);}
    rect(278,118,4,26,Blue);
    pill(50,191,220,56,0x1949);textAt(160,219,field==4?"SAVE":"NEXT",Blue,3);
    textAt(160,284,"CANCEL",Ink);
    return;
  }
  int page=pages[item];
  const char *titles[]={"EYES","DISPLAY","SD CARD","DIRECTIONS","SENSORS","ROUTINES"};
  const char *names[]={"SAPPHIRE","ICE BLUE","VIOLET","JADE","CHERRY"};
  const char *levels[]={"25","45","65","85","100"};
  const char *times[]={"15S","45S","2M","5M"};

  label(titles[page],10,3,Ink);
  for(int i=0;i<6;++i)pill(109+i*18,42,12,6,i==page?Blue:0x2988);
  for(int side:{-1,1}) {
    int cx=160+side*132;
    pill(cx-22,2,44,44,0x10E5);
    for(int j=-9;j<=9;++j)rect(cx+side*(4-abs(j))-2,24+j,5,2,Ink);
  }
  if(page==0) {
    EyeConfig shown;apply(shown);
    bool downloaded=shown.colIris!=colors[settings.color]||shown.colWhite!=(settings.color==4?cream:0);
    for(int side:{-1,1}) {
      int cx=160+side*40;
      pill(cx-37,62,74,74,shown.colIris);
      pill(cx-20-side*9,82,40,40,shown.colWhite);
    }
    label(downloaded?"STORE":names[settings.color],148,2,Ink);
    for(int i=0;i<5;++i) {
      int x=i*64;
      if(!downloaded&&settings.color==i) {pill(x+3,177,58,58,Ink);pill(x+6,180,52,52,0);}
      pill(x+10,184,44,44,colors[i]);
      if(i==int(preferred))disc(x+32,243,4,0xFEC9);
    }
  } else if(page==1) {
    label("BRIGHTNESS",64,2,item==1?Blue:Ink);choices(91,levels,5,settings.brightness);
    label("SLEEP AFTER",164,2,item==2?Blue:Ink);choices(190,times,4,settings.sleep);
  } else if(page==4){
    const char *names[]={"LOW","NORMAL","HIGH"};
    label("SHAKE",64,2,Ink);choices(91,names,3,sensitivity(0));
    label("PETTING",164,2,Ink);choices(190,names,3,sensitivity(2));
  } else if(page==5){
    char info[32]="SET CLOCK";
    if(date.valid())snprintf(info,sizeof info,"%02d %02d %04d   %02dH%02d",date.day,date.month,date.year,date.hour,date.minute);
    pill(8,60,304,48,0x1949);textAt(160,84,info,Ink);
    pill(8,118,304,52,0x1949);textAt(160,144,rocking()?"ROCK TO SLEEP ON":"ROCK TO SLEEP OFF",rocking()?0x56D5:Ink);
    pill(8,186,304,52,0x1949);textAt(160,212,settings.reserved&64?"FACE DOWN SLEEP ON":"SET FACE DOWN SLEEP",Blue);
  } else if(page==3){
    textAt(160,94,result==1?"SAVED":result<0?"SESSION ONLY":"USB DOWN",result==1?0x56D5:Ink,3);
    textAt(160,135,"SCREEN FACING YOU",Quiet);
    pill(38,170,244,62,0x1949);textAt(160,201,"CALIBRATE",Blue,3);
  } else {
    char info[28];
    if(sdReady)snprintf(info,sizeof(info),"%u MIB",capacity);
    else snprintf(info,sizeof(info),"%s","MOUNT FAILED");
    label(info,85,3,sdReady?0x56D5:0xFC88);
    label(status,130,2,Ink);
    pill(46,170,228,62,0x10E5);textAt(160,201,"RESCAN",Blue,3);
  }
  pill(0,258,151,60,0x10E5);textAt(75,288,"HOME",Ink);
  pill(166,258,154,60,buttonFocus&&item==9?Blue:0x1949);
  textAt(243,288,"DONE",buttonFocus&&item==9?0:Ink,3);
  if(buttonFocus && item!=9) {
    int y[]={205,115,214,201,201,115,214,144,212};
    rect(0,y[item]-13,3,26,0xFFFF);
  }
}
bool beginBoot(unsigned variant) {
  booting=true;
  EyeConfig cfg; apply(cfg); intro.reset(cfg,variant);
  return true;
}
bool builtInBoot() { return booting; }
bool bootFrame(uint32_t elapsed,Rect &area) { return booting && intro.frame(elapsed,area); }
void endBoot() { booting=false; }
void renderRow(int y,int x0,int x1,uint16_t *out,int step) {
  if(booting) { intro.renderRow(y,x0,x1,out,step); return; }
  for(int x=x0;x<=x1;++x,out+=step){
    int u=x-Offset,v=y-Offset;
    if(guiding)guidePoint(u,v);
    *out=(canvas && x>=Offset && x<Offset+Size && y>=Offset && y<Offset+Size)
        ?canvas[v*Size+u]:0;
  }
}
}
