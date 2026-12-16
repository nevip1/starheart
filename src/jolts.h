#pragma once
#include <stdint.h>

// Zusammenhängende Bewegungen erkennen, auch wenn zwischen zwei Bildern
// der Nulldurchgang der Beschleunigung nicht gemessen wurde.
class Jolts {
  uint32_t last = 0, lastMotion = 0;
  unsigned count = 0;
  float peak = 0, vx = 0, vy = 0, vz = 0;
  bool high = false, locked = false;
public:
  float strength() const { return peak; }
  bool busy() const { return locked || count; }
  bool blocked() const { return locked; }
  unsigned hits() const { return count; }

  unsigned update(uint32_t now, float jerk, bool playing,
                  float x=0, float y=0, float z=0, bool walking=false) {
    if (playing) {
      count = 0;
      locked = true;
      last = now;
      if (jerk > .45f) lastMotion = now;
      return 0;
    }
    if (locked) {
      // Ruhezeit während des Ausfederns mitzählen. Neue Bewegung darf
      // die Sperre nach dem Ende der Animation nicht wieder verlängern.
      if (now-lastMotion < 180 && now-last < 180) return 0;
      high = locked = false;
    }
    unsigned result = 0;
    if (count && now-last >= (walking ? 225u : 420u)) {
      result = walking ? 0 : count;
      count = 0;
    }
    if (jerk < .55f) high = false;
    const bool reversed = x*vx+y*vy+z*vz < -.35f*jerk;
    // During sustained motion require two fast reversals, even across quiet samples.
    if (walking && count && !reversed) return 0;
    if (jerk > (walking ? .9f : .78f) && (!high || reversed) && (!count || now-last >= (reversed ? 65u : 90u))) {
      if (!count || jerk>peak) peak=jerk;
      vx=x/jerk; vy=y/jerk; vz=z/jerk;
      high = true;
      last = lastMotion = now;
      if (++count == 3) {
        count = 0;
        locked = true;
        return 3;
      }
    }
    return result;
  }
};
