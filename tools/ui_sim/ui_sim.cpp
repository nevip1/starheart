// Compiles the real src/ui.cpp on the PC against stub Arduino/ESP headers, drives
// it with touches and renders every settings screen to PPM files.
//   g++ -std=c++17 -w -Itools/ui_sim/stubs -Iinclude -Isrc tools/ui_sim/ui_sim.cpp src/ui.cpp -o ui_sim
//   ./ui_sim out_dir
#include <Arduino.h>
#include "ui.h"
#include "cloud.h"
#include <cassert>
#include <cstdio>
#include <vector>
SerialT Serial;
namespace cloud{
  static Screen scr;Screen screen(){return scr;}void send(Action){} int approved=0;void approve(int v){approved=v;}
  void colors(uint16_t&,uint16_t&){}void localColor(){}
}
static const char* outDir="";
static void shot(const char* name){
  if(!*outDir)return;
  char path[256];snprintf(path,sizeof path,"%s/%s.ppm",outDir,name);
  std::vector<uint16_t> row(466);
  FILE* f=fopen(path,"wb");if(!f)return;
  fprintf(f,"P6\n466 466\n255\n");
  for(int y=0;y<466;y++){
    ui::renderRow(y,0,465,row.data(),1);
    for(int x=0;x<466;x++){
      uint16_t c=row[x];
      unsigned char p[3]={(unsigned char)((c>>11)*255/31),(unsigned char)(((c>>5)&63)*255/63),(unsigned char)((c&31)*255/31)};
      fwrite(p,1,3,f);
    }
  }
  fclose(f);
}
static void paint(const char* name){ui::paintMenu();shot(name);}
static void tap(int x,int y){ui::gesture(x+73,y+73,x+73,y+73);}
static void swipeLeft(){ui::gesture(300+73,100+73,100+73,100+73);}
static void fresh(){ui::leave();assert(ui::enter());}
int main(int argc,char** argv){
  EyeConfig defaults;ui::apply(defaults);
  assert(defaults.colIris==0x19F6 && defaults.colWhite==0x0001);
  if(argc>1)outDir=argv[1];
  ui::init();
  ui::Startup s{true,true,false,true};Rect area;
  assert(ui::beginBoot(0));
  for(unsigned ms=0;ms<9500;ms+=20)assert(ui::loadingFrame(ms,s.ready(),area,nullptr));
  shot("waiting");s.radar=true;
  assert(ui::loadingFrame(9500,s.ready(),area,nullptr));
  assert(!ui::loadingFrame(11300,s.ready(),area,nullptr));
  ui::endBoot();assert(!ui::enabled());
  snprintf(cloud::scr.title,26,"ONLINE");snprintf(cloud::scr.line,26,"NEV");cloud::scr.linked=true;
  assert(ui::enter());
  paint("home");
  // LOOK page: color swatch and brightness bar.
  tap(50,50);paint("look");
  tap(32+64*3,178);assert(ui::settings.color==3);
  tap(300,230);assert(ui::settings.brightness==4);
  tap(60,230);assert(ui::settings.brightness==0);
  // SLEEP page via swipe: timer segments and two toggles.
  swipeLeft();paint("sleep");
  tap(296,92);assert(ui::settings.sleep==3);
  tap(30,92);assert(ui::settings.sleep==0);
  bool rock=ui::rocking();tap(160,139);assert(ui::rocking()!=rock);
  assert(!(ui::settings.reserved&64));tap(160,184);assert(ui::learningFlat());
  tap(160,290);paint("faceup");assert(!ui::learningFlat());   // CANCEL
  // MOTION page: both sensitivities and the calibration row.
  swipeLeft();paint("motion");
  tap(296,92);assert(ui::sensitivity(0)==2);
  tap(30,159);assert(ui::sensitivity(2)==0);
  tap(160,215);assert(!ui::calibrating());
  // CLIPS page.
  swipeLeft();paint("wrap");assert(ui::settings.color==3);
  auto dev=[](){
    assert(!ui::holdOnline(303,223,2999));
    assert(!ui::holdOnline(120,223,3100));
    assert(ui::holdOnline(303,223,3000));
  };
  fresh();dev();tap(220,60);assert(ui::calibrating());paint("directions");
  ui::calibrationDone(false);
  // Every entry of the hub leads somewhere and BOOT-style cycling wraps around.
  fresh();dev();tap(160,190);assert(ui::noSleep);paint("nosleep");
  fresh();assert(ui::noSleep);dev();tap(160,190);assert(!ui::noSleep);
  fresh();dev();paint("dev");tap(70,60);assert(ui::dashboard());paint("live");
  tap(160,290);tap(160,145);paint("clips");swipeLeft();tap(70,290);
  tap(160,100);paint("hardware");assert(ui::energy.cell);tap(160,226);assert(!ui::energy.cell);tap(160,226);assert(ui::energy.cell);
  tap(160,290);tap(230,290);paint("reset");
  tap(160,210);assert(ui::takeRequest()==ui::Request::None);
  auto erase=[](){return ui::gesture(103,283,360,283);};
  cloud::scr.busy=true;assert(!erase());cloud::scr.busy=false;
  ui::cell.low=true;assert(!erase());ui::cell.low=false;
  tap(160,290);assert(!erase());tap(230,290);
  assert(erase());assert(ui::takeRequest()==ui::Request::Reset);
  fresh();dev();tap(160,230);paint("gift");
  tap(160,210);assert(ui::takeRequest()==ui::Request::None);
  cloud::scr.busy=true;assert(!erase());cloud::scr.busy=false;
  tap(160,290);assert(!erase());tap(160,230);
  assert(erase());assert(ui::takeRequest()==ui::Request::Gift);
  fresh();tap(160,230);paint("lock");
  tap(235,210);paint("standby");assert(ui::takeRequest()==ui::Request::None);
  tap(155,215);assert(ui::takeRequest()==ui::Request::Off);
  fresh();tap(200,230);tap(80,210);assert(ui::takeRequest()==ui::Request::Pocket);
  fresh();tap(280,230);paint("power");
  tap(160,226);assert(ui::energy.cell);ui::cell.percent=78;ui::cell.mv=3970;paint("battery");
  tap(230,26);tap(100,145);assert(ui::energy.range==2);fresh();dev();tap(65,100);tap(100,145);assert(ui::energy.range==3);paint("radar");
  fresh();tap(230,150);paint("online");
  cloud::scr.update=8;tap(220,154);paint("update");
  tap(160,210);assert(!cloud::approved);paint("approve");
  tap(160,210);assert(cloud::approved==8);cloud::scr.update=0;
  fresh();dev();tap(160,145);paint("clips2");
  // Wi-Fi setup (QR, second QR, manual) and account pairing (QR, big code).
  {auto keep=cloud::scr;
   fresh();tap(230,150);
   cloud::scr.portal=true;snprintf(cloud::scr.title,26,"STARHEART1A2B");snprintf(cloud::scr.line,26,"0123456789AB");snprintf(cloud::scr.detail,48,"192.168.4.1");
   paint("setup1");tap(160,150);paint("setup2");tap(50,300);paint("setup3");
   cloud::scr=keep;cloud::scr.pairing=true;snprintf(cloud::scr.title,26,"K7M 4QX");snprintf(cloud::scr.detail,48,"https://star.nevip.dev/?link=K7M4QX");
   paint("pair1");tap(60,300);paint("pair2");
   cloud::scr=keep;}
  fresh();ui::action(ui::Action::Select);   // from the hub: opens the first page
  unsigned seen=0;
  for(int i=0;i<30;i++){ui::action(ui::Action::Next);ui::paintMenu();seen++;}
  assert(seen==30);
  fresh();tap(160,290);   // DONE closes the menu
  puts("UI OK");
}
