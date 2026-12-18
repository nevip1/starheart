// g++ -std=c++17 -O2 -Isrc -Iinclude tools/motion_test.cpp src/eye.cpp -o /tmp/motions && /tmp/motions
#include "eye.h"
#include "jolts.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  EyeConfig quick; quick.sleepAfter_s = 45;   // the old short timer keeps the sleep check fast
  Eye eye(quick);
  assert(eye.buildSprites());
  for (int i = 0; i < (int)Motion::Count; ++i) {
    eye.react((Motion)i);
    bool moved = false;
    for (int frame = 0; frame < 190; ++frame) {
      eye.update(1.f/60);
      eye.prepare();
      Pose p;
      if (sampleMotion((Motion)i, frame/60.f, p)) {
        assert(p.scale > 0 && p.upper < .6f && p.lower < .6f);
        moved |= p.x != 0 || p.y != 0;
      }
      // Vergleiche Ausschnitte mit vollständigen Zeilen, inklusive Subpixelkanten.
      for (int y = 124 + frame%9; y < 344; y += 9) {
        uint16_t full[466], part[466];
        eye.renderRow(y, 0, 465, full, 1);
        for (int x = 0; x < 466; x += 32) {
          int end = x+31 < 466 ? x+31 : 465;
          eye.renderRow(y, x, end, part+x, 1);
        }
        assert(!memcmp(full, part, sizeof(full)));
      }
    }
    assert(moved && eye.mood() == Mood::AWAKE);
  }
  // Drei Rucke erzeugen nur eine Reaktion. Auch bei Nachschwingen
  // darf keine neue Sequenz beginnen.
  Jolts detector;
  for (int j=0; j<3; ++j) {
    assert(detector.update(150*j,1.3f,false)==(j==2 ? 3u : 0u));
    assert(!detector.update(150*j+40,.1f,false));
  }
  assert(detector.strength()==1.3f);
  assert(!detector.update(510,1.2f,true));
  assert(!detector.update(600,1.2f,false));
  assert(!detector.update(870,.1f,false) && !detector.busy());
  assert(!detector.update(920,1.3f,false));
  assert(!detector.update(1030,1.3f,false)); // anhaltend, kein neuer Ruck
  assert(detector.update(1340,.1f,false)==1);
  assert(!detector.update(1540,1.3f,false));
  assert(!detector.update(1600,.1f,false));
  assert(!detector.update(1710,1.3f,false));
  assert(detector.update(2130,.1f,false)==2);

  // Mehrere Schüttelbewegungen ohne abgetastete Nullpunkte, auch bei
  // 37 ms Bilddauer. Im Ausfedern ist noch Bewegung oberhalb von 0,45 g.
  Jolts repeated;
  uint32_t now=0;
  for (int pass=0; pass<10; ++pass) {
    for (int k=0;k<3;++k) {
      float ax=k==1 ? -1.25f : 1.25f;
      assert(repeated.update(now,1.25f,false,ax)==(k==2 ? 3u : 0u));
      now+=111;
    }
    for (int i=0;i<50;++i,now+=37) assert(!repeated.update(now,.62f,true));
    for (int i=0;i<6;++i,now+=37) assert(!repeated.update(now,.62f,false));
    assert(!repeated.busy());
  }
  // Ein einzelner dauerhafter Ausschlag ist keine Schüttelbewegung.
  for (int i=0;i<40;++i,now+=37) assert(repeated.update(now,1.4f,false,1.4f)!=3);

  uint32_t keys[3];
  for (int n=0; n<3; ++n) {
    eye.shake();
    int minX=466, maxX=0, minY=466, maxY=0;
    for (int i=0; i<120; ++i) {
      if (i==90) eye.shake();
      eye.update(1.f/60);
      eye.prepare();
      if (i<114) assert(eye.mood()==Mood::SHAKE);
      if (i==40) keys[n]=eye.visualKey();
      uint16_t row[466];
      int left=466, right=0, top=466, bottom=0, blue=0;
      for (int y=0;y<466;++y) {
        eye.renderRow(y,0,465,row,1);
        for (int x=0;x<466;++x) {
          uint16_t v=row[x];
          if (!v) continue;
          assert((v>>11)<=3 && ((v>>5)&63)<=15 && (v&31)<=22);
          if ((v&31)>=21) ++blue;
          int dx=2*x-465,dy=2*y-465;
          assert(dx*dx+dy*dy<466*466);
          if (x<left) left=x;
          if (x>right) right=x;
          if (y<top) top=y;
          if (y>bottom) bottom=y;
        }
      }
      assert(blue>15000);
      int cx=(left+right)/2, cy=(top+bottom)/2;
      if (cx<minX) minX=cx;
      if (cx>maxX) maxX=cx;
      if (cy<minY) minY=cy;
      if (cy>maxY) maxY=cy;
      if (i==119) assert(cx>=230 && cx<=235 && cy>=223 && cy<=228);
    }
    printf("Shake %d: %d x %d px travel\n",n+1,maxX-minX,maxY-minY);
    assert(maxX-minX>45 && maxY-minY>55);
    assert(eye.mood()==Mood::AWAKE);
  }
  assert(keys[0]!=keys[1] && keys[1]!=keys[2] && keys[0]!=keys[2]);
  // Die schwarze Pupille im blauen Ring anhand der eingeschlossenen Pixel messen.
  // Verschieben allein darf diesen Test nicht bestehen.
  Eye bounce(EyeConfig{});
  assert(bounce.buildSprites());
  eyeSeed(93);
  bounce.shake(1);
  bool squeezed=false, stretched=false;
  for (int i=0;i<165;++i) {
    bounce.driveShake(1);
    bounce.update(1.f/60);
    bounce.prepare();
    Rect area=bounce.contentRect();
    int width=0, height=0;
    for (int y=area.y0; y<=area.y1; ++y) {
      uint16_t row[466];
      bounce.renderRow(y,0,465,row,1);
      int x=area.x0, mid=(area.x0+area.x1)/2;
      while(x<mid && !row[x]) ++x;
      while(x<mid && row[x]) ++x;
      int start=x;
      while(x<mid && !row[x]) ++x;
      if (x<mid && x>start) {
        ++height;
        if (x-start>width) width=x-start;
      }
    }
    squeezed |= height>8 && width>2*height;
    stretched |= width>20 && height>width*1.12f;
  }
  assert(squeezed && stretched);

  // Gleicher Zufallsstart: Stärke und Dauer müssen jeweils den Ausschlag erhöhen.
  auto range = [&](float force) {
    Eye probe(EyeConfig{});
    eyeSeed(42);
    probe.shake(force);
    float early=0, late=0;
    for (int i=0;i<240;++i) {
      probe.driveShake(force);
      probe.update(1.f/60);
      probe.prepare();
      assert(probe.mood()==Mood::SHAKE);
      auto r=probe.contentRect();
      float dx=(r.x0+r.x1)*.5f-233, dy=(r.y0+r.y1)*.5f-226;
      float distance=dx*dx+dy*dy;
      if (i<60) early+=distance;
      if (i>=180) late+=distance;
    }
    assert(late>early);
    for (int i=0;i<120;++i) probe.update(1.f/60);
    assert(probe.mood()==Mood::AWAKE);
    return early;
  };
  float soft=range(.05f), hard=range(1.f);
  assert(hard>soft);
  for (int i=0; i<56*60; ++i) eye.update(1.f/60);
  assert(eye.mood() == Mood::SLEEP);
  eye.poke();
  assert(eye.mood() == Mood::AWAKE && eye.zRect().empty());
  puts("Motion tests OK");
}
