#include "eye.h"
#include <cassert>
#include <cstdio>

int main(){
  Memories m;
  Calendar c{2026,12,17,8,2};
  assert(!m.record(c)&&!m.record(c)&&m.hours[8]==1);
  c.hour=11;assert(m.record(c));
  m.count(m.colors,5,4);assert(m.favorite()==4);
  Eye e(EyeConfig{});
  e.memory=m;e.clock=c;e.clock.hour=15;e.contact();e.update(.01f);
  assert(e.current()==Motion::Excited);
  e.respond(Cue::Double);assert(e.current()==Motion::Knock);
  e.hide();e.stir();assert(e.peeking()&&e.mood()==Mood::SLEEP);
  e.clock.hour=8;e.poke();assert(e.current()==Motion::Stretch);
  e.hide();e.poke();assert(e.current()==Motion::Peekaboo);
  e.hide();
  for(int i=0;i<9100;i++)e.update(.02f);
  e.stir();assert(!e.peeking()&&e.depth()>.99f);
  e.clock.hour=0;e.clock.minute=0;e.update(.02f);
  assert(e.mood()==Mood::SLEEP&&e.dreaming()&&e.memory.midnight==20261217);
  Eye f(EyeConfig{});
  for(int i=0;i<3;i++)f.petEnd(.6f,200);
  assert(f.current()==Motion::Suspicious);
  f.memory.mood=128;f.restore();assert(f.personality.irritation>.49f);
  puts("Routine tests OK");
}
