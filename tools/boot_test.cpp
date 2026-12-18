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
  unsigned hits=0;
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
  for(unsigned ms=0;ms<BootIntro::Welcome+100;ms+=19){
    assert(hello.frame(ms,r));
    if(!r.empty())for(int y=r.y0;y<=r.y1;y++)hello.renderRow(y,r.x0,r.x1,sky.data()+466*y+r.x0,1);
    for(int y=0;y<466;++y)hello.renderRow(y,0,465,full.data()+466*y,1);
    assert(sky==full);
  }
  assert(hello.frame(BootIntro::Duration+BootIntro::Extra-1,r));
  for(int y=0;y<466;++y)hello.renderRow(y,0,465,full.data()+466*y,1);
  assert(!hello.frame(BootIntro::Duration+BootIntro::Extra,r));
  BootIntro title;title.reset(EyeConfig{},variant);
  assert(title.frame(1400,r));
  uint16_t row[466];title.renderRow(233,0,465,row,1);
  assert(row[118]); // n is still visible during the longer greeting
  assert(!intro.frame(BootIntro::Duration,r));
  assert(full[226*466+63] && full[226*466+402]);
  printf("Intro dirty region test passed: %d frames, avg %ld pixels/frame\n",frames,pixels/frames);
}
}
