#include "eye.h"
#include <cassert>
#include <cstdio>
int main(){
  Calendar date{2028,2,29,23,5};assert(date.valid()&&date.night());
  date.year=2027;assert(!date.valid());
  date.day=14;assert(date.holiday()==Motion::Valentine);
  Trace t;
  for(int i=0;i<36;i++)t.point(233+120*cosf(i*.18f),233+120*sinf(i*.18f));
  assert(t.circle());t=Trace{};
  for(int i=0;i<80;i++)t.point(i%2?70:320,220);
  assert(!t.circle());
  for(float z=-1.f;z<=1.f;z+=2.f){
    FlatGuide guide;Body test;uint8_t flags=17;
    for(int i=0;i<200;i++){
      assert(!guide.sample(true,.7f,0,z,.02f,flags));
      assert(test.sample(.02f,FlatGuide::normalized(flags,z),0,0,false)==Body::None);
    }
    for(int i=0;i<80;i++)if(guide.sample(true,0,0,z,.02f,flags))break;
    assert((flags&64)&&(flags&17)==17);
    for(int i=0;i<180;i++)test.sample(.02f,FlatGuide::normalized(flags,z),0,0,false);
    assert(!test.hidden);
    for(int i=0;i<90;i++)test.sample(.02f,FlatGuide::normalized(flags,-z),0,0,false);
    assert(test.hidden);
    for(int i=0;i<20;i++)test.sample(.02f,FlatGuide::normalized(flags,z),0,0,false);
    assert(!test.hidden);
  }
  Body b;
  int hide=0,reveal=0,spin=0;
  for(int i=0;i<120;i++)hide+=b.sample(.02f,-1,0,0,false)==Body::Hide;
  for(int i=0;i<120;i++)reveal+=b.sample(.02f,1,0,0,false)==Body::Reveal;
  for(int i=0;i<70;i++)spin+=b.sample(.02f,0,0,270,false)==Body::Whirl;
  assert(hide==1&&reveal==1&&spin==1);
  for(int mode=0;mode<3;mode++){
    Body a;int rocks=0;
    for(int i=0;i<120;i++)a.sample(.02f,0,0,0,true);
    for(int i=0;i<490;i++)rocks+=a.sample(.02f,0,.1f,45*sinf(i*(mode==1?.23f:.07f)),mode!=0)==Body::Rock;
    assert(rocks==(mode==2?1:0));
  }
  Pack p;FILE *f=fopen("sd/eyes.txt","r");assert(f&&p.load(f));fclose(f);
  Pose pose;assert(p.sample(.3f,pose)&&pose.x<0);
  f=tmpfile();fputs("STARHEART1\n0,0,0,110,0,0\n900,255,1,99,0,0\n",f);rewind(f);
  assert(!p.load(f)&&p.count==9);fclose(f);
  Eye e(EyeConfig{});e.clock={2026,12,25,11,30};
  for(int i=0;i<350;i++)e.update(.02f);
  assert(e.current()==Motion::Snow&&e.memory.lastEvent==20261225);
  e.shake();float anger=e.personality.irritation;
  for(int i=0;i<25;i++){e.stroke(12);e.update(.02f);}
  e.petEnd(-.6f,230);assert(e.memory.valid()&&e.memory.side<0&&e.memory.bond>0&&e.personality.irritation<anger);
  e.petEnd(.6f,1100);assert(e.current()==Motion::Tickle);
  e.circle(1);assert(e.current()==Motion::Orbit);
  e.pokeSide(-1);e.buildSprites();
  for(int i=0;i<10;i++)e.update(.02f);
  e.prepare();int visible[2]={};uint16_t pixels[466];
  for(int y=0;y<466;y++){e.renderRow(y,0,465,pixels,1);for(int x=0;x<466;x++)visible[x>232]+=pixels[x]!=0;}
  assert(visible[0]<visible[1]*.6f);
  Eye normal(EyeConfig{});normal.hide();normal.poke();normal.hide();normal.poke();assert(normal.personality.irritation>0);
  for(int night=0;night<2;night++){
    EyeConfig quick;quick.sleepAfter_s=45;Eye idle(quick);idle.clock={2026,12,12,night?23:10,0};bool called=false;
    for(int i=0;i<2800;i++){idle.update(.02f);called|=idle.current()==Motion::Yoohoo;}
    assert(called==!night&&idle.mood()==Mood::SLEEP);
  }
  puts("Companion OK");
}
