// g++ -std=c++11 -O2 -Isrc -Iinclude tools/motion_test.cpp src/eye.cpp -o /tmp/motions && /tmp/motions
#include "eye.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  Eye eye(EyeConfig{});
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
  eye.shake();
  for (int i=0; i<240; ++i) {
    if (i==90) eye.shake();
    eye.update(1.f/60);
    eye.prepare();
    if (i<230) assert(eye.mood()==Mood::SHAKE);
  }
  assert(eye.mood()==Mood::AWAKE);
  for (int i=0; i<56*60; ++i) eye.update(1.f/60);
  assert(eye.mood() == Mood::SLEEP);
  eye.poke();
  assert(eye.mood() == Mood::AWAKE && eye.zRect().empty());
  puts("Motion tests OK");
}
