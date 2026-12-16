#include <initializer_list>
#include "compass.h"
#include "motion_health.h"
#include "eye.h"
#include <cassert>
#include <cstdio>
int main(){
  for(int h:{-1,1}){
    Compass c;
    for(int i=0;i<80;i++)c.sample(0,0,1,.02f);
    assert(!c.step);
    for(int i=0;i<5;i++){
      float t=.7f+i*h*1.57079633f;
      if(i)for(int j=0;j<90;j++)c.sample(c.x[i-1],c.y[i-1],0,.02f);
      assert(c.step==i);
      for(int j=0;j<42;j++)c.sample(cosf(t),sinf(t),0,.02f);
      assert(c.step==i+1);
    }
    float x,y,hand;c.axes(x,y,hand);
    assert(hand==h&&fabsf(x-cosf(.7f))<.001f&&fabsf(y-sinf(.7f))<.001f);
  }
  WakeMotion wake;
  assert(!wake.sample(.02f,1,0));
  for(int i=0;i<100;i++)assert(!wake.sample(.02f,.01f,.03f));
  for(int i=0;i<4;i++)wake.sample(.02f,.16f,0);
  assert(wake.sample(.02f,.16f,0));
  MotionHealth m;
  for(unsigned t=0;t<1800;t+=20)assert(m.fresh(t,1,2,8192));
  assert(!m.fresh(1800,1,2,8192));
  assert(m.fresh(1820,2,2,8192));
  assert(m.fresh(5000,2,2,8192));
  Eye e(EyeConfig{});
  e.respond(Cue::Flip);
  for(int i=0;i<1100;i++){
    e.hanging();e.update(.02f);
    if(i<85)assert(!e.woozy());
    if(i==220)assert(e.woozy()>.2f&&e.woozy()<.8f);
    if(i>400)assert(e.woozy()>.99f&&e.mood()==Mood::AWAKE);
  }
  for(int i=0;i<180;i++)e.update(.02f);
  assert(!e.woozy());
  puts("Directions OK");
}
