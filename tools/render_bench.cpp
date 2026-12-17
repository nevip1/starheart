// Timing of Eye::renderRow per mood on the PC (best of several runs). Compare before/after a change:
//   g++ -O2 -Iinclude -Isrc tools/render_bench.cpp src/eye.cpp -o rb && ./rb
#include "eye.h"
#include <cstdio>
#include <chrono>
#include <vector>
#include <algorithm>
static void run(Eye &e,float s){for(float t=0;t<s;t+=1/60.f)e.update(1/60.f);}
static double bench(Eye&e){
  e.prepare();Rect r=e.contentRect();std::vector<uint16_t> row(466);double best=1e9;
  for(int rep=0;rep<15;rep++){
    auto t0=std::chrono::steady_clock::now();
    for(int k=0;k<10;k++)for(int y=r.y0;y<=r.y1;y++)e.renderRow(y,r.x0,r.x1,row.data(),1);
    best=std::min(best,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count()/10);
  }
  return best;
}
int main(){
  EyeConfig cfg;
  #define S(name,setup) {Eye e(cfg);e.buildSprites();run(e,.3f);setup;printf("%-16s %.3f ms\n",name,bench(e));}
  S("awake",run(e,.3f))
  S("look",e.setTilt(true,.8f,-.4f);run(e,.6f))
  S("loved",e.tap();run(e,1.0f))
  S("shake",e.shake();run(e,.5f))
  S("dizzy",e.dizzy();run(e,.7f))
  S("grumpy",e.dizzy();run(e,3.6f))
  S("sleepy",e.forceSleepy();run(e,3.f))
  S("asleep+zzz",e.forceSleepy();run(e,13.f))
  S("dreaming",e.forceSleepy();run(e,14.f);e.dreamNow();run(e,1.2f))
}
