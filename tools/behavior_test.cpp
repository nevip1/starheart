#include "handling.h"
#include "eye.h"
#include <cassert>
#include <cstdio>
int main(){
  Personality p;
  for(unsigned i=0;i<6;++i){p.choose(Cue::Poke,.5f);p.tick(.2f,false);}
  assert(p.irritation>.7f);
  float old=p.irritation;
  p.choose(Cue::Pet,.3f);assert(p.irritation<old&&p.trust>.35f);
  for(unsigned i=0;i<2000;++i)p.tick(.02f,false);
  assert(!p.irritation);
  Motion last=Motion::Count;
  for(int i=0;i<50;++i){Motion m=p.choose(Cue::Idle,.2f);assert(m!=last);last=m;}
  Handling h;
  auto sample=[&](float v,float z,float jerk){return h.update(.02f,v,z,fabsf(jerk),jerk,0);};
  for(int i=0;i<100;++i)assert(sample(0,1,0)==Cue::Count);
  sample(-.55f,.5f,.28f);
  int lifts=0,lands=0,flips=0;
  for(int i=0;i<130;++i)lifts+=sample(-1,0,0)==Cue::Lift;
  assert(lifts==1);
  sample(0,1,.25f);
  for(int i=0;i<120;++i)lands+=sample(0,1,0)==Cue::Land;
  assert(lands==1);
  for(int i=0;i<200;++i)flips+=sample(1,0,0)==Cue::Flip;
  assert(flips==1);
  h=Handling{};
  for(int i=0;i<500;++i)assert(sample(-.8f,.3f,.23f*sinf(.25f*i))==Cue::Count);
  h=Handling{};
  for(int i=0;i<500;++i)assert(sample(-.8f,.3f,.53f*sinf(.25f*i))==Cue::Count);
  h=Handling{};
  int gentle=0;
  for(int i=0;i<60;++i)gentle+=sample(-1,0,i>16||i%8?0:(i%16?.44f:-.44f))==Cue::Gentle;
  assert(gentle==1);
  Eye e(EyeConfig{});
  e.power(false,true);e.update(.02f);assert(e.personality.low&&e.personality.energy<=.19f);
  e.power(true,false);for(int i=0;i<100;++i)e.update(.02f);
  assert(e.personality.energy>.19f);
  puts("Behavior tests OK");
}
