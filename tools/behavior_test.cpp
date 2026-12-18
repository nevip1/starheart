#include "jolts.h"
#include "handling.h"
#include "hold_ring.h"
#include <vector>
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
  for(int axis=0;axis<4;++axis) {
    Orientation o;flips=0;
    float x=cosf(axis*1.5707963f),y=sinf(axis*1.5707963f);
    for(int i=0;i<60;++i)assert(!o.sample(0,0,1,.02f,0));
    assert(!o.ready);
    for(int i=0;i<30;++i)o.sample(x,y,0,.02f,0);
    assert(o.ready);
    for(int i=0;i<60;++i)assert(!o.sample(y,-x,0,.02f,0));
    for(int pass=0;pass<2;++pass){
      for(int i=0;i<100;++i)flips+=o.sample(-.84f*x,-.84f*y,.54f,.02f,.13f);
      assert(o.flipped && flips==pass+1);
      for(int i=0;i<30;++i)o.sample(x,y,0,.02f,.02f);
      assert(!o.flipped);
    }
  }
  Orientation tilted;
  for(int i=0;i<20;i++)tilted.sample(.6f,0,.8f,.02f,0);
  assert(tilted.ready);
  for(int i=0;i<20;i++)tilted.sample(-.5f,.2f,.84f,.02f,.27f);
  assert(tilted.flipped);
  HoldRing ring;
  assert(!ring.progress(239)&&ring.progress(1999)<96&&ring.progress(2000)==96);
  std::vector<uint16_t> partial(466*466),full(466*466);
  for(unsigned n=1;n<=96;n++) {
    Rect r=ring.advance(n);
    for(int y=r.y0;y<=r.y1;y++)ring.overlay(y,r.x0,r.x1,&partial[y*466+r.x0],1,1);
    for(int y=0;y<466;y++)ring.overlay(y,0,465,&full[y*466],1,1);
    assert(partial==full);
  }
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
  Eye pet(EyeConfig{});
  assert(pet.buildSprites());
  for(int i=0;i<180;++i){pet.stroke(1);pet.update(1.f/60);}
  assert(pet.comfort()==0);
  float initial=pet.personality.trust;
  for(int i=0;i<220;++i) {
    pet.stroke(9);pet.update(1.f/60);
    if(i==32)assert(pet.comfort()>.09f&&pet.comfort()<.5f);
  }
  assert(pet.comfort()>.95f&&pet.personality.trust>initial);
  pet.finishPet();
  for(int i=0;i<60;++i)pet.update(1.f/60);
  assert(pet.comfort()>.95f&&pet.mood()==Mood::AWAKE&&pet.zRect().empty());
  pet.prepare();
  int visible=0;uint16_t pixels[466];
  for(int y=0;y<466;++y) {
    pet.renderRow(y,0,465,pixels,1);
    for(auto pixel:pixels)if(pixel)++visible;
  }
  assert(visible>3000&&visible<9900);
  for(int i=0;i<180;++i)pet.update(1.f/60);
  assert(pet.comfort()<.01f);
  Jolts j;
  for(unsigned t=0;t<3000;t+=20){
    float x=t%300==0?1.2f:0;
    assert(!j.update(t,x,false,x,0,0,true));
  }
  for(unsigned pass=0;pass<5;++pass){
    unsigned t=4000+pass*2000;
    assert(!j.update(t,1.1f,false,1.1f,0,0,true));
    assert(!j.update(t+80,1.1f,false,-1.1f,0,0,true));
    assert(j.update(t+160,1.1f,false,1.1f,0,0,true)==3);
    j.update(t+250,.1f,true);
  }
  Eye shy(EyeConfig{});shy.react(Motion::Hide);
  for(int n=0;n<8000;++n)shy.update(.02f);
  assert(shy.hiding());shy.visit(true);assert(!shy.hiding());
  shy.react(Motion::Hide);shy.contact();assert(!shy.hiding());
  shy.memory.bond=.8f;shy.returnHome(3700);assert(shy.mood()==Mood::LOVE);
  for(int n=0;n<6;n++)shy.circle(1);
  assert(shy.memory.likes(2));
  Eye cable(EyeConfig{});Motion a=Motion::Count,b=Motion::Count;
  for(int n=0;n<8;n++){
    cable.power(true,false);assert(cable.current()!=a);a=cable.current();
    cable.unplug();assert(cable.current()!=b);b=cable.current();
  }
  Eye bench(EyeConfig{});bench.noSleep=true;
  bench.forceSleepy();bench.hide();
  for(int n=0;n<16000;n++){bench.update(.02f);assert(bench.mood()!=Mood::SLEEPY&&bench.mood()!=Mood::SLEEP);}
  bench.noSleep=false;bench.forceSleepy();assert(bench.mood()==Mood::SLEEPY);
  Eye nap(EyeConfig{});
  unsigned style=9, dream=9;
  for(int n=0;n<8;n++){
    nap.forceSleepy();
    assert(nap.sleepStyle()!=style); style=nap.sleepStyle();
    for(int k=0;k<410;k++)nap.update(.02f);
    assert(nap.mood()==Mood::SLEEP);
    for(int k=0;k<2450;k++){nap.update(.02f);assert(!nap.dreaming());}
    for(int k=0;k<1100&&!nap.dreaming();k++)nap.update(.02f);
    assert(nap.dreaming()&&nap.dreamStyle()!=dream&&nap.brightness()<.3f);
    dream=nap.dreamStyle();
    nap.poke();nap.prepare();
    assert(!nap.dreaming()&&nap.mood()==Mood::AWAKE&&nap.zRect().empty());
  }
  puts("Behavior tests OK");
}
