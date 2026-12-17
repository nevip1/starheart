// Pixel-exact regression test for the eye renderer.
// Drives the eye through random events and every motion (awake and asleep) and hashes
// all rendered rows. Any speed-up of src/eye.cpp must leave this output unchanged:
//   g++ -O2 -Iinclude -Isrc tools/render_regress.cpp src/eye.cpp -o rr && ./rr 2>/dev/null | diff - tools/render_regress.expected
// If a visual change is intended, regenerate the expected file and say so in the commit.
#include "eye.h"
#include <cstdio>
#include <vector>
#include <cstdint>
static long cMood[16],cDream,cPeek;
static uint64_t H=1469598103934665603ull;
static void mixh(uint16_t v){H^=v;H*=1099511628211ull;}
static uint32_t r=12345;static uint32_t rnd(){r^=r<<13;r^=r>>17;r^=r<<5;return r;}
int main(){
  EyeConfig cfg;
  for(int sc=0;sc<12;sc++){
    eyeSeed(777+sc);
    Eye e(cfg);e.buildSprites();
    r=991+sc*7919;
    std::vector<uint16_t> row(466);
    for(int step=0;step<2400;step++){
      int k=rnd()%260;
      if(k==0)e.tap();else if(k==1)e.shake();else if(k==2)e.dizzy();else if(k==3)e.forceSleepy();
      else if(k==4)e.poke();else if(k==5)e.dreamNow();else if(k==6)e.react(Motion::Peek);
      else if(k==7)e.setTilt(true,(rnd()%200-100)/100.f,(rnd()%200-100)/100.f);else if(k==8)e.setTilt(false,0,0);
      else if(k==9)e.stroke((rnd()%100)/10.f);else if(k==10)e.circle(rnd()%2?1:-1);
      float dt=(sc%3==0?1/60.f:sc%3==1?1/30.f:1/15.f);
      if(sc>=6&&step%400>200)dt=1/20.f;
      e.update(dt*(1+(rnd()%3)));
      if(step%4==0){
        e.prepare();Rect c=e.contentRect();cMood[(int)e.mood()&15]++;if(e.dreaming())cDream++;if(e.peeking())cPeek++;
        for(int y=c.y0;y<=c.y1;y+=1){
          e.renderRow(y,c.x0,c.x1,row.data(),1);
          for(int x=0;x<=c.x1-c.x0;x++)mixh(row[x]);
          // a narrow band too, as the device renders in strips
          int a=c.x0+37,b=c.x0+211;if(b>c.x1)b=c.x1;if(a<=b){e.renderRow(y,a,b,row.data(),1);for(int x=0;x<=b-a;x++)mixh(row[x]);}
        }
      }
    }
    printf("scenario %d %016llx\n",sc,(unsigned long long)H);

  }

  // Phase 2: every motion, awake and asleep (Zs, closed line, dreaming, peeking).
  for(int asleep=0;asleep<2;asleep++)for(int m=0;m<(int)Motion::Count;m++){
    eyeSeed(4242+m);Eye e(cfg);e.buildSprites();
    std::vector<uint16_t> row(466);
    for(float t=0;t<.3f;t+=1/60.f)e.update(1/60.f);
    if(asleep){e.forceSleepy();for(float t=0;t<14.f;t+=1/30.f)e.update(1/30.f);if(m%3==0)e.dreamNow();}
    if(!asleep)e.react((Motion)m);
    for(int step=0;step<150;step++){
      if(asleep&&step==70)e.react((Motion)m);
      e.update(1/30.f);
      if(step%3==0){
        e.prepare();Rect c=e.contentRect();cMood[(int)e.mood()&15]++;if(e.dreaming())cDream++;if(e.peeking())cPeek++;
        for(int y=c.y0;y<=c.y1;y++){e.renderRow(y,c.x0,c.x1,row.data(),1);for(int x=0;x<=c.x1-c.x0;x++)mixh(row[x]);
          int a=c.x0+61,b=c.x0+250;if(b>c.x1)b=c.x1;if(a<=b){e.renderRow(y,a,b,row.data(),1);for(int x=0;x<=b-a;x++)mixh(row[x]);}}
      }
    }
    printf("motion %d asleep %d %016llx\n",m,asleep,(unsigned long long)H);
  }
  for(int i=0;i<16;i++)if(cMood[i])fprintf(stderr,"mood %d: %ld frames\n",i,cMood[i]);fprintf(stderr,"dreaming %ld peeking %ld\n",cDream,cPeek);
}
