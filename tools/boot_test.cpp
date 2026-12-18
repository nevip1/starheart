// g++ -O2 -Iinclude -Isrc tools/boot_test.cpp -o /tmp/boot_test && /tmp/boot_test
#include "boot_intro.h"
#include <cassert>
#include <vector>
#include <cstdio>
int main() {
  static_assert(BootIntro::Launch>=2300,"Wordmark should remain visible longer");
  static_assert(BootIntro::Catch-BootIntro::Launch==2780,"Keep ball flight duration");
  static_assert(BootIntro::Duration-BootIntro::Split==780,"Keep eye transition duration");
  for(unsigned variant=0;variant<4;++variant) {
  int hits=0;
  for(int ms=0;ms<=2780;++ms) {
    auto b=BootIntro::bounce(ms,variant);
    assert(b.x*b.x+b.y*b.y <= (BootIntro::Wall+.005f)*(BootIntro::Wall+.005f));
    if(b.hits>hits) { assert(b.vx*b.nx+b.vy*b.ny<0); printf("impact %d ms\n",ms); }
    assert(b.hits>=hits); hits=b.hits;
  }
  assert(hits>=3);
  printf("Pong collision test passed: %u bounces, inward reflections\n",hits);
  BootIntro intro; intro.reset(EyeConfig{},variant);
  std::vector<uint16_t> partial(466*466), full(466*466);
  Rect r;
  int winks=0;bool closed=false;
  int frames=0; long pixels=0;
  for(unsigned ms=0;ms<BootIntro::Duration;ms+=17) {
    assert(intro.frame(ms,r)); if(r.empty()) continue;
    ++frames; pixels+=(r.x1-r.x0+1)*(r.y1-r.y0+1);
    for(int y=r.y0;y<=r.y1;++y) intro.renderRow(y,r.x0,r.x1,partial.data()+y*466+r.x0,1);
    for(int y=0;y<466;++y) intro.renderRow(y,0,465,full.data()+y*466,1);
    assert(partial==full);
    // Outer edge of the top colon dot lights up only when stretched into a wink.
    if(ms>=400&&ms<2000){
      bool wide=full[222*466+306]!=0;
      if(wide&&!closed)++winks;
      closed=wide;
    }
  }
  assert(winks==1);
  BootIntro hello; hello.reset(EyeConfig{},variant,true);
  std::vector<uint16_t> sky(466*466);
  for(unsigned ms=0;ms<BootIntro::FirstDuration;ms+=37){
    assert(hello.frame(ms,r));
    if(!r.empty())for(int y=r.y0;y<=r.y1;y++)hello.renderRow(y,r.x0,r.x1,sky.data()+466*y+r.x0,1);
    for(int y=0;y<466;++y)hello.renderRow(y,0,465,full.data()+466*y,1);
    assert(sky==full);
  }
  assert(hello.frame(BootIntro::FirstDuration-1,r));
  for(int y=0;y<466;++y)hello.renderRow(y,0,465,full.data()+466*y,1);
  assert(!hello.frame(BootIntro::FirstDuration,r));
  BootIntro normal;normal.reset(EyeConfig{},variant);
  for(unsigned f=0;f<600;++f){
    unsigned ms=f*1000/60;
    auto checkBand=[](const Rect &strip){assert(strip.y1-strip.y0<32);};
    assert(normal.loadingFrame(ms,true,r,checkBand));
    if(ms>2600&&ms<8100)assert(!r.empty());

    if(ms==1400||ms>=8850){
      uint16_t pixel;
      normal.renderRow(100,233,233,&pixel,1);
      assert(pixel==0);
    }
  }
  assert(normal.loadingFrame(9999,true,r));
  assert(!normal.loadingFrame(10000,true,r));
  // Simulate delayed hardware for both timelines, including the gift intro.
  for(bool gift:{false,true}){
    BootIntro pending;pending.reset(EyeConfig{},variant,gift);
    unsigned release=12500;
    uint16_t line[466];
    int lastX=-1;bool moved=false;
    for(unsigned ms=0;ms<release;ms+=25){
      assert(pending.loadingFrame(ms,false,r));
      if(ms<11000)continue;
      pending.renderRow(233,0,465,line,1);
      assert(line[0]==0xffff||line[465]==0xffff);
      bool ink=false;
      for(int y=r.y0;y<=r.y1&&!ink;++y){
        pending.renderRow(y,r.x0,r.x1,line,1);
        for(int x=0;x<=r.x1-r.x0;++x)if(line[x]==0x0845)ink=true;
      }
      assert(ink);
      if(lastX>=0&&r.x0!=lastX)moved=true;
      lastX=r.x0;
    }
    assert(moved);
    assert(pending.loadingFrame(release,true,r));
    unsigned finish=release+(gift?BootIntro::Split-BootIntro::Catch+BootIntro::Meeting:1800);
    assert(pending.loadingFrame(finish-1,true,r));
    pending.renderRow(30,232,232,line,1);
    assert(line[0]==0); // No white backdrop after late hardware readiness.
    assert(!pending.loadingFrame(finish,true,r));
  }
  // Check motion itself, not just agreement between two render paths.
  BootIntro reverse; reverse.reset(EyeConfig{},variant);
  for(unsigned ms=1850;ms<3450;ms+=25){
    assert(reverse.shutdownFrame(ms,r));
    unsigned flight=BootIntro::Duration-1-ms-(BootIntro::Launch+480);
    auto ball=BootIntro::bounce(0,variant);
    for(unsigned i=2;i<=flight;i+=2)ball.advance(18);
    if(ball.age<90)continue; // Impact squash shifts the visual center.
    uint16_t center;
    reverse.renderRow(int(233+ball.y),int(233+ball.x),int(233+ball.x),&center,1);
    assert(center==0x0845);
  }
  BootIntro off; off.reset(EyeConfig{},variant);
  for(unsigned ms=0;ms<BootIntro::Duration;ms+=17){
    assert(off.shutdownFrame(ms,r));
    uint16_t edge[466];
    off.renderRow(232,0,465,edge,1);
    if(ms<1100||ms>4200)assert(!edge[20]&&!edge[445]);
    if(ms>1900&&ms<3300)assert(edge[20]==0xffff||edge[445]==0xffff);
  }
  assert(!off.shutdownFrame(BootIntro::Duration,r));
  BootIntro title;title.reset(EyeConfig{},variant);
  assert(title.frame(1400,r));
  uint16_t row[466];title.renderRow(233,0,465,row,1);
  assert(row[118]); // n is still visible during the longer greeting
  assert(!intro.frame(BootIntro::Duration,r));
  assert(full[226*466+63] && full[226*466+402]);
  printf("Intro dirty region test passed: %d frames, avg %ld pixels/frame\n",frames,pixels/frames);
}
}
