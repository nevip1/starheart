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
static bool booting=false,checking=false;
static BootIntro intro;
static unsigned item=0;
enum class View {Home,Dev,Gift,Reset,Erasing,ResetFailed,Hardware,Detail,Live,Lock,Power,Cloud,Update,Standby};
static View view=View::Home;
EnergyOptions energy;
static EnergyOptions savedEnergy;
RadarSense radar;
CellSense cell;
bool worn=false;
bool noSleep=false; // Session only. Never write a bench test to NVS.
static bool radarTab=false;
static int confirmBuild=0;
void refreshEnergy(){if(inMenu&&(view==View::Dev||view==View::Gift||view==View::Reset||view==View::Hardware||view==View::Power||view==View::Home))redraw=true;}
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
void showClock(Calendar value){date=value;if(inMenu)redraw=true;}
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
    if(p.getBytesLength("energy")==sizeof energy)p.getBytes("energy",&energy,sizeof energy);
    if(!energy.valid())energy=EnergyOptions{};
    savedEnergy=energy;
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
  learning=false;guiding=false;result=0;field=-1;
  if(!alloc()) return false;
  view=View::Home;request=Request::None;
  inMenu=true; buttonFocus=false; item=0; redraw=true; return true;
}
void leave() {
  if(memcmp(&settings,&saved,sizeof(settings))||memcmp(&energy,&savedEnergy,sizeof energy)) {
    Preferences p;
    if(p.begin("starheart",false)) {
      if(p.putBytes("energy",&energy,sizeof energy)==sizeof energy)savedEnergy=energy;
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
  if(view==View::Cloud||view==View::Update){
    auto now=cloud::screen();
    if(memcmp(&now,&displayed,sizeof now)!=0)return true;
  }else if(view==View::Home){
    auto now=cloud::screen();
    if(memcmp(&now,&displayed,sizeof now)!=0)return true;
  }
  return redraw;
}
// Three everyday pages. SD tools open separately from DEV.
// Items: 0 color, 1 brightness | 2 sleep timer, 3 rock, 4 face down, 5 clock |
//        6 shake, 7 petting, 8 directions | 9 SD clips | 10 DONE.
static const int pages[]={0,0,1,1,1,1,2,2,2,3,2};
static const int pageStart[]={0,2,6};
static const int Pages=3;
// Vertical extent of every control, shared by drawing and touch.
static const int rowTop[]   ={152,208, 52,119,164,209, 52,119,186, 186, 0};
static const int rowHeight[]={ 56, 44, 62, 40, 40, 40, 62, 62, 58,  58, 0};
static void openClock(){draft=date.valid()?date:Calendar{2026,1,1,12,0};field=0;clockError=false;}
static void focus(unsigned n) {
  item=n; result=0; redraw=true;
  if(item==9) scanCard();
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
  if(a==Action::Next) focus(item==8?10:item>=9?0:item+1);
  else switch(item) {
    case 0: cloud::localColor();settings.color=(settings.color+1)%5;break;
    case 1: settings.brightness=(settings.brightness+1)%5;break;
    case 2: settings.sleep=(settings.sleep+1)%4;break;
    case 3: settings.reserved^=16;break;
    case 4: toggleFlat();break;
    case 5: openClock();break;
    case 6: case 7:{int shift=(item-6)*2;setGain(shift,(sensitivity(shift)+1)%3);break;}
    case 8: startGuide();break;
    case 9: scanCard();break;
    case 10:return true;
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
  if(view==View::Reset||view==View::Gift){
    if(y>=258&&abs(dx)<25&&abs(dy)<25)view=View::Dev;
    auto c=cloud::screen();
    if(x>=10&&x<=82&&y>=180&&y<=244&&x+dx>=244&&abs(dy)<=40&&
       !c.busy&&!c.portal&&!c.pairing&&!cell.low){
      if(view==View::Gift)request=Request::Gift;
      else {view=View::Erasing;request=Request::Reset;}
      return true;
    }
    return false;
  }
  if(view!=View::Detail){
    if(abs(dx)>28||abs(dy)>28||x<0||x>=320||y<0||y>=320)return false;
    if(view==View::Home){
      if(y>=258)return true;
      if(y>=206){
        if(x>=10&&x<106)view=View::Dev;
        if(x>=112&&x<208)view=View::Lock;
        if(x>=214&&x<310)view=View::Power;
        return false;
      }
      int card=(y>=104?2:0)+(x>=158?1:0);
      if(card==3){view=View::Cloud;removing=false;}
      else{const unsigned first[]={0,2,6};view=View::Detail;focus(first[card]);}
    }else if(view==View::Dev){
      if(y>=258){if(x<152)view=View::Home;else if(x>=168)view=View::Reset;}
      else if(x>=18&&x<302){
        if(y>=40&&y<79)view=View::Live;
        if(y>=84&&y<123)view=View::Hardware;
        if(y>=128&&y<167){view=View::Detail;focus(9);}
        if(y>=172&&y<211&&!cell.low)noSleep=!noSleep;
        if(y>=216&&y<255)view=View::Gift;
      }
    }else if(view==View::Hardware){
      if(y>=258)view=View::Dev;
      else if(y>=204&&y<254&&x>=18&&x<302){energy.cell^=1;cell=CellSense{};}
    }else if(view==View::Live){
      if(y>=258)view=View::Dev;
    }else if(view==View::Power){
      if(y>=258)view=View::Home;
      else if(y>=8&&y<=51)radarTab=x>=160;
      else if(radarTab){
        if(y>=132&&y<173){energy.range=(energy.range+1)%4;radar=RadarSense{};}
        if(y>=176&&y<216)energy.filter=(energy.filter+1)%3;
        if(y>=218&&y<257)energy.wear^=1;
      }else{
        if(y>=152&&y<198&&x>=18&&x<302)energy.mode=(x-18)/95;

      }
    }else if(view==View::Update){
      if(displayed.busy)return false;
      if(y>=258){view=View::Cloud;confirmBuild=0;}
      else if(y>=172&&y<242&&x>=25&&x<295){
        if(!displayed.update)cloud::send(cloud::SyncNow);
        else if(cell.percent<0||cell.percent>=30){
          if(confirmBuild==displayed.update){cloud::approve(confirmBuild);confirmBuild=0;}
          else confirmBuild=displayed.update;
        }
      }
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
        if(x>=160){confirmBuild=0;view=View::Update;cloud::send(cloud::SyncNow);}
        else if(!displayed.update||x<160)cloud::send(cloud::SyncNow);
      }else if(!menuRows&&y>=186&&y<247){
        if(removing){cloud::send(cloud::Forget);removing=false;}
        else if(displayed.confirm)cloud::send(cloud::Confirm);
        else if(!displayed.portal)cloud::send(cloud::Setup);
      }
    }else if(y>=257){view=View::Home;}
    else if(view==View::Lock&&y>=180&&y<247){
      if(x>=166&&x<310)view=View::Standby;
      else if(x>=10&&x<154){request=Request::Pocket;return true;}
    }else if(view==View::Standby&&y>=181&&y<243&&x>=35&&x<285){
      if(!cloud::screen().busy){request=Request::Off;return true;}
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
  if(swipe || (abs(dx)<25 && abs(dy)<25 && y>=-10 && y<50 && (x<61 || x>=259))) {
    if(page==3)return false;
    int direction=swipe?(dx<0?1:-1):(x<61?-1:1);
    focus(pageStart[(page+direction+Pages)%Pages]);return false;
  }
  if(abs(dx)>30 || abs(dy)>30)return false;
  if(y>=251&&y<320){
    if(x>=0&&x<152)view=page==3?View::Dev:View::Home;
    return x>=166&&x<320;
  }
  if(x<0 || x>=320)return false;
  auto in=[&](int i){return y>=rowTop[i]&&y<rowTop[i]+rowHeight[i];};
  auto clampi=[](int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;};
  auto seg=[&](int n){return clampi((x-18)*n/284,0,n-1);};
  if(page==0){
    if(in(0)){cloud::localColor();settings.color=clampi(x/64,0,4);item=0;}
    else if(in(1)&&x>=44){settings.brightness=clampi((x-56)*5/252,0,4);item=1;}
  }else if(page==1){
    if(in(2)){settings.sleep=seg(4);item=2;}
    else if(in(3)){settings.reserved^=16;item=3;}
    else if(in(4)){toggleFlat();item=4;}
    else if(in(5)){openClock();item=5;}
  }else if(page==2){
    if(in(6)){setGain(0,seg(3));item=6;}
    else if(in(7)){setGain(2,seg(3));item=7;}
    else if(in(8)){startGuide();item=8;}
  }else if(in(9)){item=9;scanCard();}
  return false;
}
// Blend two RGB565 colors, t=0..256 moves from a to b.
static uint16_t mix(uint16_t a,uint16_t b,int t) {
  int r=((a>>11)*(256-t)+(b>>11)*t)>>8;
  int g=(((a>>5)&63)*(256-t)+((b>>5)&63)*t)>>8;
  int c=((a&31)*(256-t)+(b&31)*t)>>8;
  return uint16_t(r<<11|g<<5|c);
}
static void blend(int x,int y,uint16_t c,int cover) {
  if(x<0||y<0||x>=Size||y>=Size||cover<=0)return;
  uint16_t &d=canvas[y*Size+x];
  d=cover>=256?c:mix(d,c,cover);
}
// Rounded rectangle with smoothed left and right edges.
static void rrect(int x,int y,int w,int h,float r,uint16_t color) {
  if(w<=0||h<=0)return;
  if(r>h*.5f)r=h*.5f;
  if(r>w*.5f)r=w*.5f;
  for(int j=0;j<h;++j) {
    int yy=y+j;
    if(yy<0||yy>=Size)continue;
    float d=0;
    if(j+.5f<r)d=r-j-.5f;
    else if(j+.5f>h-r)d=j+.5f-(h-r);
    float inset=d>0?r-sqrtf(fmaxf(0.f,r*r-d*d)):0.f;
    int whole=int(inset);
    int cover=int((1.f-(inset-whole))*256);
    for(int i=max(0,x+whole+1);i<min(Size,x+w-whole-1);++i)canvas[yy*Size+i]=color;
    blend(x+whole,yy,color,cover);
    if(w>1)blend(x+w-1-whole,yy,color,cover);
  }
}
static void pill(int x,int y,int w,int h,uint16_t color) {rrect(x,y,w,h,h*.5f,color);}
static void textAt(int cx,int cy,const char *s,uint16_t color,int scale=2) {
  int x=cx-((int)strlen(s)*6-1)*scale/2;
  for(;*s;++s,x+=6*scale) {
    int k=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':-1;
    if(*s=='%'){
      rect(x,cy-3*scale,2*scale,2*scale,color);rect(x+3*scale,cy+scale,2*scale,2*scale,color);
      for(int i=0;i<5;i++)rect(x+i*scale,cy+(2-i)*scale,scale,scale,color);
    }
    if(*s=='.')rect(x+2*scale,cy+2*scale,scale,scale,color);
    if(k<0)continue;
    for(int j=0;j<7;++j)for(int i=0;i<5;++i)
      if(font[k][j]&(16>>i))rect(x+i*scale,cy-7*scale/2+j*scale,scale,scale,color);
  }
}
static void disc(int x,int y,int r,uint16_t c){pill(x-r,y-r,2*r,2*r,c);}
static int textWidth(const char *s,int scale){return (int(strlen(s))*6-1)*scale;}
static void textLeft(int x,int cy,const char *s,uint16_t color,int scale=2){textAt(x+textWidth(s,scale)/2,cy,s,color,scale);}
static void textRight(int x,int cy,const char *s,uint16_t color,int scale=2){textAt(x-textWidth(s,scale)/2,cy,s,color,scale);}
// Palette for the redesigned settings.
static constexpr uint16_t Card=0x10E5, CardHi=0x2189, Green=0x57CD;
static const uint16_t accents[]={0xFEC9,0xB49F,0x57CD,0x6DDF,0xFCF4,0x47F7,0x95BE,0xFAF0};
static void card(int x,int y,int w,int h,uint16_t color=Card){rrect(x,y,w,h,16,color);}
static void toggle(int x,int cy,bool on,uint16_t accent){
  pill(x,cy-15,54,30,on?accent:0x31A6);
  disc(x+(on?39:15),cy,11,on?0:0x9CF3);
}
// Equal-width choices inside x 18..302.
static void segments(int y,int h,const char *const *names,int count,int selected,uint16_t accent){
  const int gap=4,w=(284-gap*(count-1))/count;
  for(int i=0;i<count;++i){
    int x=18+i*(w+gap);
    pill(x,y,w,h,i==selected?accent:CardHi);
    textAt(x+w/2,y+h/2,names[i],i==selected?0:Ink);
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
    case 9:for(int i=0;i<4;i++){int h=7+i*7;rect(x-16+i*9,y+14-h,6,h,c);}break;
  }
}
static void paintHub(){
  static const char *sleepTimes[]={"15S","45S","2M","5M"};
  static const char *feel[]={"LOW","MID","HIGH"};
  static const char *colorNames[]={"SAPPHIRE","ICE BLUE","VIOLET","JADE","CHERRY"};
  displayed=cloud::screen();
  EyeConfig shown;apply(shown);
  const bool store=shown.colIris!=colors[settings.color]||shown.colWhite!=(settings.color==4?cream:0);
  char value[4][16];
  snprintf(value[0],sizeof value[0],"%s",store?"STORE":colorNames[settings.color]);
  snprintf(value[1],sizeof value[1],"AFTER %s",sleepTimes[settings.sleep]);
  snprintf(value[2],sizeof value[2],"SHAKE %s",feel[sensitivity(0)]);
  const bool online=displayed.linked&&!strcmp(displayed.title,"ONLINE");
  snprintf(value[3],sizeof value[3],"%.11s",online?displayed.line:displayed.linked?displayed.title:"SET UP");
  const char *titles[]={"LOOK","SLEEP","MOTION","ONLINE"};
  const int glyphs[]={0,2,3,9},accent[]={0,1,2,3};
  for(int i=0;i<4;i++){
    int x=i%2?162:8,y=i/2?106:4;
    uint16_t tone=accents[accent[i]];
    card(x,y,150,96,mix(0,tone,46));
    disc(x+34,y+27,21,mix(0,tone,80));
    glyph(glyphs[i],x+34,y+27,tone,mix(0,tone,80));
    textLeft(x+14,y+60,titles[i],Ink,3);
    textLeft(x+14,y+82,value[i],mix(Quiet,tone,150));
  }
  // Live status light on the ONLINE card.
  disc(288,124,6,online?Green:displayed.update?0xFEC9:0x4A69);
  const char *chips[]={"DEV","LOCK","PWR"};
  const uint16_t tones[]={0x47F7,0x95BE,0xFAF0};
  for(int i=0;i<3;i++){
    int x=10+i*102;
    pill(x,208,96,44,mix(0,tones[i],46));
    textAt(x+48,230,chips[i],tones[i]);
  }
  pill(60,262,200,50,Blue);
  char done[18]="DONE";
  if(cell.percent>=0)snprintf(done,sizeof done,"DONE   %d%%",cell.percent);
  textAt(160,287,done,0,cell.percent>=0?2:3);
}
// Shared look of the secondary screens: tinted pill buttons and a quiet BACK.
static void button(int x,int y,int w,int h,const char *text,uint16_t tone,bool solid,int scale=2){
  pill(x,y,w,h,solid?tone:mix(0,tone,46));
  textAt(x+w/2,y+h/2,text,solid?0:tone,scale);
}
static void backButton(int y,int h,const char *text,int x=70,int w=180){
  pill(x,y,w,h,Card);textAt(x+w/2,y+h/2,text,Ink);
}
static void qrBox(const char *payload,const char *fallback){
  SetupQR qr;
  // Six pixels per module, full four-module white border on each side.
  rect(49,27,222,222,0xffff);
  if(qr.encode(payload)){
    for(int y=0;y<29;y++)for(int x=0;x<29;x++)
      if(qr.pixels[y][x])rect(73+6*x,51+6*y,6,6,0);
  }else textAt(160,150,fallback,0);
}
static void paintSetup(const cloud::Screen& s){
  const uint16_t tone=accents[3];
  if(setupPage==2){
    textAt(160,22,"MANUAL SETUP",Ink,3);
    const char *names[]={"NETWORK","PASSWORD","OPEN IN BROWSER"};
    const char *values[]={s.title,s.line,s.detail};
    for(int i=0;i<3;i++){
      int y=52+i*72;
      card(8,y,304,64,mix(0,tone,36));
      textLeft(22,y+16,names[i],mix(Quiet,tone,150));
      textLeft(22,y+42,values[i],i==1?tone:Ink,i==2?2:3);
    }
  }else{
    // Step dots: 1 join Wi-Fi, 2 open setup.
    for(int i=0;i<2;i++)disc(145+i*30,13,i==setupPage?6:4,i==setupPage?tone:0x31A6);
    char payload[80];
    if(setupPage)snprintf(payload,sizeof payload,"http://%s/",s.detail);
    else snprintf(payload,sizeof payload,"WIFI:T:WPA;S:%s;P:%s;;",s.title,s.line);
    qrBox(payload,"TAP MANUAL");
    textAt(160,262,setupPage?s.detail:s.title,Ink);
  }
  button(0,276,104,44,setupPage==2?"QR":"MANUAL",accents[1],false);
  button(108,276,100,44,setupPage?"WIFI":"NEXT",tone,true);
  button(212,276,108,44,"CANCEL",accents[7],false);
}
static void paintPairing(const cloud::Screen& s){
  const uint16_t tone=accents[2];
  if(pairPage){
    textAt(160,22,"LINK YOUR STAR",Ink,3);
    card(8,52,304,92,mix(0,tone,36));
    textLeft(22,68,"1  SIGN IN AT",mix(Quiet,tone,150));
    textAt(160,98,"STAR.NEVIP.DEV",tone,3);
    textAt(160,126,"2  TAP LINK A STAR",Ink);
    card(8,154,304,104,mix(0,tone,60));
    textLeft(22,170,"3  ENTER THIS CODE",mix(Quiet,tone,150));
    textAt(160,216,s.title,Ink,5);
  }else{
    for(int i=0;i<2;i++)disc(145+i*30,13,i==1?6:4,i==1?tone:0x31A6);
    qrBox(s.detail,"ENTER CODE");
    textAt(160,262,s.title,Ink,3);
  }
  button(0,276,208,44,pairPage?"SHOW QR":"BIG CODE",accents[1],false);
  button(212,276,108,44,"CANCEL",accents[7],false);
}
static void paintCloud(){
  auto next=cloud::screen();
  if(next.pairing&&!displayed.pairing)pairPage=0;
  if(next.portal&&(!displayed.portal||next.phone!=displayed.phone))setupPage=next.phone?1:0;
  displayed=next;
  if(displayed.portal){paintSetup(displayed);return;}
  if(displayed.pairing){paintPairing(displayed);return;}
  const auto& s=displayed;
  const uint16_t tone=removing?accents[7]:accents[3];
  const bool menuRows=s.linked&&!removing&&!s.confirm&&!s.busy;
  const bool online=s.linked&&!removing&&!strcmp(s.title,"ONLINE");
  card(8,6,304,menuRows?112:116,mix(0,tone,36));
  disc(36,34,12,online?Green:s.busy?accents[0]:mix(0,tone,120));
  textLeft(58,34,removing?"FORGET WIFI":s.title,Ink,3);
  textAt(160,72,removing?"REMOVE LOCAL LINK":s.line,tone);
  textAt(160,menuRows?98:96,removing?"AND WIFI PASSWORD":s.detail,menuRows?mix(Quiet,tone,150):Ink);
  if(s.busy)return;
  if(menuRows){
    button(10,128,144,60,"SYNC",Green,true);
    button(166,128,144,60,"UPDATE",accents[0],s.update>0);
    button(10,196,144,56,"SET UP",tone,true);
    button(166,196,144,56,"FORGET",accents[7],false);
  }else if(removing||s.confirm||!s.linked){
    button(35,186,250,60,removing?"FORGET":s.confirm?"CONFIRM":"SET UP",removing?accents[7]:tone,true,3);
  }
  backButton(262,54,(removing||s.portal||s.confirm)?"CANCEL":"BACK");
}
static void energyPage(){
  const char* tabs[]={"BATTERY","RADAR"};
  segments(9,39,tabs,2,radarTab,radarTab?Blue:Green);
  char v[32];
  if(!radarTab){
    uint16_t tone=cell.low?accents[7]:Green;
    card(12,56,296,88,mix(0,tone,28));
    pill(27,72,80,40,tone);rect(107,84,5,16,tone);pill(31,76,72,32,Panel);
    if(cell.percent>0)pill(34,79,4+62*cell.percent/100,26,tone);
    if(cell.percent>=0)snprintf(v,sizeof v,"%d%%",cell.percent);
    else strcpy(v,energy.cell?"WAIT":"OFF");
    textAt(204,88,v,Ink,4);
    if(cell.percent>=0){
      if(cell.minutes>0)snprintf(v,sizeof v,"EST %d MIN",cell.minutes);
      else snprintf(v,sizeof v,"%s",cell.charging?"RISING":cell.powered()?"ON POWER":"ESTIMATE");
    }else strcpy(v,energy.cell?"CHECK VOLTAGE":"USB ONLY");
    textAt(160,125,v,tone);
    const char* modes[]={"AUTO","ECO","FULL"};
    segments(153,42,modes,3,energy.mode,Blue);
    textAt(160,226,energy.cell?"BATTERY MODE":"CELL SETUP IN DEV",Quiet);
  }else{
    card(12,55,296,71,Panel);
    uint32_t age=millis()-radar.last;
    const char* state=!energy.range?"OFF":worn?"ON THE GO":!radar.valid?"NO SIGNAL":
      age>3000?"WAITING":!radar.nearby?"CLEAR":radar.trend>0?"CLOSER":radar.trend<0?"AWAY":"PRESENT";
    textAt(160,77,state,radar.nearby?Green:Ink,3);
    snprintf(v,sizeof v,"%d CM  %u VISITS",radar.cm,radar.visits%10000);
    textAt(160,106,energy.range&&radar.valid&&age<=3000?v:"RADAR",Blue);
    const char* range[]={"RANGE OFF","RANGE 1 M","RANGE 2 M","RANGE 3 M"};
    const char* filter[]={"RESPONSE FAST","RESPONSE NORMAL","RESPONSE CALM"};
    button(18,133,284,38,range[energy.range],Blue,false);
    button(18,176,284,38,filter[energy.filter],accents[1],false);
    button(18,219,284,36,energy.wear?"WEAR AUTO":"WEAR OFF",Green,false);
  }
  backButton(262,54,"BACK");
}
static void updatePage(){
  displayed=cloud::screen();
  if(displayed.update!=confirmBuild)confirmBuild=0;
  bool low=cell.percent>=0&&cell.percent<30;
  char v[32];snprintf(v,sizeof v,"BUILD %d",displayed.update);
  textAt(160,35,"UPDATE",Ink,4);
  textAt(160,87,displayed.busy?displayed.title:displayed.update?v:displayed.title,Blue);
  textAt(160,129,low?"CHARGE TO 30%":confirmBuild?"KEEP POWER ON":displayed.update?"READY TO INSTALL":displayed.line,Ink);
  button(25,172,270,70,displayed.busy?"WAIT":!displayed.update?"CHECK AGAIN":low?"LOW CELL":confirmBuild?"CONFIRM":"INSTALL",accents[0],true,3);
  backButton(262,54,"BACK");
}
static void paintUtility(){
  bool off=view==View::Standby;
  if(view==View::Live){
    textAt(160,19,"LIVE MOTION",Ink,3);
    const bool oks[]={motionOK,touchOK};
    const char *names[]={"IMU","TOUCH"};
    for(int i=0;i<2;i++){
      const uint16_t c=oks[i]?Green:accents[7];
      pill(8+i*158,40,146,26,mix(0,c,46));
      disc(26+i*158,53,6,c);
      char t[14];snprintf(t,sizeof t,"%s %s",names[i],oks[i]?"OK":"LOST");
      textLeft(40+i*158,53,t,c);
    }
    const uint16_t tones[]={0x54BF,Green,0xFCF4};
    for(int k=0;k<3;k++){
      int y=98+k*44;
      card(8,y-19,304,38,Card);
      disc(30,y,11,mix(0,tones[k],70));
      textAt(30,y,k==0?"X":k==1?"Y":"Z",tones[k]);
      pill(52,y-5,168,10,CardHi);
      rect(135,y-9,2,18,Quiet);
      if(!motionOK)continue;
      int n=int(fmaxf(-78,fminf(78,axis[k]*70)));
      disc(136+n,y,8,tones[k]);
      char v[14];snprintf(v,sizeof v,"%s%d",axis[k]<0?"-":"",int(fabsf(axis[k])*1000));
      textRight(300,y,v,Ink);
    }
    char info[30];snprintf(info,sizeof info,"MG   SPIN %d DPS",int(fabsf(spin)));
    textAt(160,236,motionOK?info:"WAITING FOR IMU",motionOK?mix(Quiet,Blue,150):accents[7]);
  }else{
    const uint16_t tone=off?accents[7]:accents[6];
    disc(160,50,36,mix(0,tone,60));
    glyph(off?8:7,160,50,tone,mix(0,tone,60));
    textAt(160,108,off?"STANDBY":"POCKET",Ink,3);
    card(8,128,304,46,mix(0,tone,36));
    textAt(160,143,off?"HOLD SCREEN 2 SEC":"SWIPE UP TWICE",mix(Quiet,tone,150));
    textAt(160,162,off?(energy.cell?"OR CONNECT POWER":"TO WAKE"):"TO UNLOCK",Ink);
    if(off)button(35,181,250,62,"STANDBY",tone,true,3);
    else{
      button(10,181,144,62,"LOCK",tone,true,3);
      button(166,181,144,62,"STANDBY",accents[7],false);
    }
  }
  backButton(262,54,"BACK");
}
void resetFailed(){view=View::ResetFailed;redraw=true;}
void paintMenu() {
  clear();redraw=false;
  if(view==View::ResetFailed){textAt(160,134,"SAVE FAILED",accents[7],3);textAt(160,183,"CHECK STORAGE",Ink);backButton(262,54,"BACK");return;}
  if(view==View::Erasing){
    textAt(160,134,"RESETTING",Blue,3);
    textAt(160,183,"KEEP POWER ON",Ink);return;
  }
  if(view==View::Gift){
    textAt(160,27,"GIFT MODE",Blue,3);
    textAt(160,66,"KEEP LOOK AND MEMORY",Ink);
    textAt(160,91,"WIFI STAYS LINKED",Quiet);
    textAt(160,122,energy.cell?"USB OR HOLD 2S":"HOLD 2S TO WAKE",Ink);
    textAt(160,149,date.valid()&&date.date()>20261225?"PLAY FIRST LIGHT":"REPLAY THRU DEC 25",Blue);
    auto c=cloud::screen();
    button(10,180,300,64,cell.low?"LOW CELL":c.busy||c.portal||c.pairing?"CLOSE WIFI TASK":"SWIPE RIGHT TO ARM",Blue,false);
    backButton(262,54,"CANCEL");return;
  }
  if(view==View::Reset){
    textAt(160,28,"RESET STAR",accents[7],3);
    textAt(160,72,"ERASE MEMORIES",Ink);
    textAt(160,99,"SETTINGS AND WIFI",Ink);
    textAt(160,132,"UNLINK THIS STAR",Quiet);
    textAt(160,157,"KEEP SD AND ACCOUNT",Quiet);
    auto c=cloud::screen();
    button(10,180,300,64,cell.low?"LOW CELL":c.busy||c.portal||c.pairing?"CLOSE WIFI TASK":"SWIPE RIGHT TO ERASE",accents[7],false);
    backButton(262,54,"CANCEL");return;
  }
  if(view==View::Dev){
    textAt(160,26,"DEV",Blue,3);
    button(18,40,284,39,"LIVE MOTION",Blue,false);
    button(18,84,284,39,"RADAR AND CELL",Green,false);
    button(18,128,284,39,"SD CLIPS",0xFCF4,false);
    button(18,172,284,39,cell.low?"LOW CELL":noSleep?"NO SLEEP ON":"NO SLEEP OFF",cell.low?Quiet:noSleep?Green:Blue,noSleep);
    button(18,216,284,39,"GIFT MODE",Blue,true);
    button(10,262,142,50,"BACK",Blue,false);
    button(168,262,142,50,"RESET",accents[7],false);return;
  }
  if(view==View::Hardware){
    char v[40];
    textAt(160,23,"HARDWARE",Green,3);
    card(12,46,296,73,Panel);
    for(unsigned i=0;i<16;++i){
      int d=radar.graph[(radar.head+i)%16];
      int h=min(45,d*45/300);
      rect(19+i*5,102-h,3,1+h,radar.valid&&d?Blue:Quiet);
    }
    snprintf(v,sizeof v,"%u PKT",unsigned(radar.packets));
    textAt(201,68,radar.valid?v:"OT1 GPIO 5",Blue);
    snprintf(v,sizeof v,"AGE %lu S",(unsigned long)((millis()-radar.last)/1000));
    textAt(201,94,radar.valid?v:"CHECK RX",Quiet);
    card(12,126,296,69,Panel);
    snprintf(v,sizeof v,"%d MV",cell.mv);
    textAt(160,148,energy.cell?v:"CELL OFF",Ink,3);
    textAt(160,178,"GPIO 4   ADC",Quiet);
    button(18,205,284,46,energy.cell?"CELL ON":"ENABLE CELL",Green,false);
    backButton(262,54,"BACK");return;
  }
  if(view==View::Power){energyPage();return;}
  if(view==View::Update){updatePage();return;}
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
  static const char *titles[]={"LOOK","SLEEP","MOTION","CLIPS"};
  const uint16_t tone=accents[page==3?4:page];
  const char *names[]={"SAPPHIRE","ICE BLUE","VIOLET","JADE","CHERRY"};
  const char *times[]={"15S","45S","2M","5M"};
  const char *feel[]={"LOW","NORMAL","HIGH"};

  textAt(160,22,titles[page],tone,3);
  if(page!=3)for(int i=0;i<Pages;++i)pill(136+i*18,42,12,6,i==page?tone:0x2988);
  if(page!=3)for(int side:{-1,1}) {
    int cx=160+side*132;
    pill(cx-22,2,44,44,Card);
    for(int j=-9;j<=9;++j)rect(cx+side*(4-abs(j))-2,24+j,5,2,Ink);
  }
  if(page==0) {
    EyeConfig shown;apply(shown);
    bool downloaded=shown.colIris!=colors[settings.color]||shown.colWhite!=(settings.color==4?cream:0);
    card(8,52,304,96,mix(0,shown.colIris,40));
    for(int side:{-1,1}) {
      int cx=160+side*38;
      pill(cx-31,60,62,62,shown.colIris);
      pill(cx-16-side*8,76,32,32,shown.colWhite);
    }
    textAt(160,136,downloaded?"FROM THE STORE":names[settings.color],Ink);
    for(int i=0;i<5;++i) {
      int cx=32+i*64;
      if(!downloaded&&settings.color==i){disc(cx,178,25,Ink);disc(cx,178,22,0);}
      disc(cx,178,19,colors[i]);
      if(i==int(preferred))disc(cx,206,3,0xFEC9);
    }
    glyph(1,28,230,tone,0);
    for(int i=0;i<5;++i){
      int h=10+i*5;
      pill(56+i*52,242-h,46,h,i<=int(settings.brightness)?mix(tone,0xFFFF,i*20):CardHi);
    }
  } else if(page==1) {
    card(8,rowTop[2],304,rowHeight[2]);
    textLeft(22,rowTop[2]+14,"SLEEP AFTER",Quiet);
    segments(rowTop[2]+28,28,times,4,settings.sleep,tone);
    card(8,rowTop[3],304,rowHeight[3]);
    textLeft(22,rowTop[3]+20,"ROCK TO SLEEP",Ink);toggle(244,rowTop[3]+20,rocking(),tone);
    card(8,rowTop[4],304,rowHeight[4]);
    textLeft(22,rowTop[4]+20,"FACE DOWN SLEEP",Ink);toggle(244,rowTop[4]+20,settings.reserved&64,tone);
    card(8,rowTop[5],304,rowHeight[5]);
    char info[24]="NOT SET";
    if(date.valid())snprintf(info,sizeof info,"%02d.%02d.%04d %02d.%02d",date.day,date.month,date.year,date.hour,date.minute);
    textLeft(22,rowTop[5]+20,"CLOCK",Ink);textRight(298,rowTop[5]+20,info,tone);
  } else if(page==2){
    card(8,rowTop[6],304,rowHeight[6]);
    textLeft(22,rowTop[6]+14,"SHAKE",Quiet);
    segments(rowTop[6]+28,28,feel,3,sensitivity(0),tone);
    card(8,rowTop[7],304,rowHeight[7]);
    textLeft(22,rowTop[7]+14,"PETTING",Quiet);
    segments(rowTop[7]+28,28,feel,3,sensitivity(2),tone);
    card(8,rowTop[8],304,rowHeight[8]);
    textLeft(22,rowTop[8]+29,"DIRECTIONS",Ink);
    pill(172,rowTop[8]+9,128,40,tone);
    textAt(236,rowTop[8]+29,result==1?"SAVED":result<0?"SESSION ONLY":"CALIBRATE",0);
  } else {
    char info[28];
    if(sdReady)snprintf(info,sizeof(info),"%u MIB",capacity);
    else snprintf(info,sizeof(info),"%s","NO CARD");
    card(8,56,304,120,mix(0,tone,36));
    glyph(5,56,102,tone,mix(0,tone,36));
    textAt(204,92,info,sdReady?Green:0xFC88,3);
    textAt(204,128,status,Ink);
    card(8,rowTop[9],304,rowHeight[9]);
    pill(40,rowTop[9]+9,240,40,tone);textAt(160,rowTop[9]+29,"RESCAN CARD",0,3);
  }
  pill(0,258,151,60,Card);textAt(75,288,page==3?"DEV":"HOME",Ink);
  pill(166,258,154,60,buttonFocus&&item==10?Blue:CardHi);
  textAt(243,288,"DONE",buttonFocus&&item==10?0:Ink,3);
  if(buttonFocus&&item!=10)rect(0,rowTop[item]+6,4,rowHeight[item]-12,0xFFFF);
}
bool paintStartup(const Startup &s,uint32_t elapsed){
  if(!alloc())return false;
  checking=true;
  memset(canvas,255,Size*Size*sizeof(uint16_t));
  constexpr uint16_t navy=0x08E8,sky=0x19DD,soft=0xEF7F;
  bool failed=elapsed>=5000&&!s.ready();
  float phase=elapsed*.004f;
  int gaze=int(7*sinf(phase)),bob=int(3*cosf(phase));
  for(int side:{-1,1}){
    int cx=160+side*30;
    pill(cx-27,12+bob,54,62,sky);
    disc(cx-side*7+gaze,44+bob,14,navy);
  }
  textAt(160,101,failed?"CHECK STAR":s.ready()?"READY":"WAKING UP",navy,3);
  pill(29,124,262,8,soft);
  if(s.passed())pill(29,124,65*s.passed()+2,8,sky);
  const char* labels[]={"MOTION","TOUCH","RADAR","BATTERY"};
  const bool ok[]={s.motion,s.touch,s.radar,s.battery};
  char pct[12];snprintf(pct,sizeof pct,"%d%%",cell.percent);
  for(int i=0;i<4;i++){
    int y=156+27*i;
    bool off=(i==2&&!energy.range)||(i==3&&!energy.cell);
    uint16_t color=off?0x634E:ok[i]?0x03AF:failed?0xB9A6:sky;
    disc(40,y,5,color);
    textLeft(55,y,labels[i],navy);
    textRight(280,y,off?"OFF":ok[i]?(i==3?pct:"OK"):failed?"RETRY":"...",color);
  }
  if(failed){
    pill(13,263,140,48,sky);textAt(83,287,"RETRY",0xffff);
    pill(167,263,140,48,soft);textAt(237,287,"SKIP",navy);
  }else{
    for(int k=0;k<3;++k)disc(140+20*k,286+int(4*sinf(phase*2-k)),4,sky);
  }
  return true;
}
void endStartup(){checking=false;release();}
bool beginBoot(unsigned variant,bool welcome) {
  booting=true;
  EyeConfig cfg; apply(cfg); intro.reset(cfg,variant,welcome);
  return true;
}
bool builtInBoot() { return booting; }
bool bootFrame(uint32_t elapsed,Rect &area) { return booting && intro.frame(elapsed,area); }
void endBoot() { booting=false; }
void renderRow(int y,int x0,int x1,uint16_t *out,int step) {
  if(booting) { intro.renderRow(y,x0,x1,out,step); return; }
  if(!guiding){                                 // plain copy: black border, then one canvas row
    int x=x0;
    if(canvas&&y>=Offset&&y<Offset+Size){
      const uint16_t *src=canvas+(y-Offset)*Size;
      for(;x<Offset&&x<=x1;++x,out+=step)*out=checking?0xffff:0;
      for(;x<Offset+Size&&x<=x1;++x,out+=step)*out=src[x-Offset];
    }
    for(;x<=x1;++x,out+=step)*out=checking?0xffff:0;
    return;
  }
  for(int x=x0;x<=x1;++x,out+=step){
    int u=x-Offset,v=y-Offset;
    guidePoint(u,v);
    *out=(canvas && x>=Offset && x<Offset+Size && y>=Offset && y<Offset+Size)
        ?canvas[v*Size+u]:0;
  }
}
}
