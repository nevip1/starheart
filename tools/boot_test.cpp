// g++ -O2 -Iinclude -Isrc tools/boot_test.cpp -o /tmp/boot_test && /tmp/boot_test
#include "boot_intro.h"
#include <cassert>
#include <vector>
#include <cstdio>
int main() {
  BootIntro intro; intro.reset();
  std::vector<uint16_t> partial(466*466), full(466*466);
  Rect r;
  int frames=0; long pixels=0;
  for(unsigned ms=0;ms<BootIntro::Duration;ms+=17) {
    assert(intro.frame(ms,r)); if(r.empty()) continue;
    ++frames; pixels+=(r.x1-r.x0+1)*(r.y1-r.y0+1);
    for(int y=r.y0;y<=r.y1;++y) intro.renderRow(y,r.x0,r.x1,partial.data()+y*466+r.x0,1);
    for(int y=0;y<466;++y) intro.renderRow(y,0,465,full.data()+y*466,1);
    assert(partial==full);
  }
  assert(!intro.frame(BootIntro::Duration,r));
  for(auto p:full) assert(p==0);
  printf("Intro dirty region test passed: %d frames, avg %ld pixels/frame\n",frames,pixels/frames);
}
