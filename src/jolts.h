#pragma once
#include <stdint.h>

// Zähle getrennte Spitzen. Ein oder zwei Rucke erst nach einer Pause
// melden, damit eine Schüttelbewegung nur eine Reaktion erzeugt.
class Jolts {
  uint32_t last = 0;
  unsigned count = 0;
  float peak = 0;
  bool high = false, locked = false;
public:
  float strength() const { return peak; }
  bool busy() const { return locked || count; }

  unsigned update(uint32_t now, float jerk, bool playing) {
    if (playing) {
      count = 0;
      locked = true;
      last = now;
      return 0;
    }
    if (locked) {
      if (jerk > .45f) last = now;
      if (now-last < 250) return 0;
      high = locked = false;
    }
    unsigned result = 0;
    if (count && now-last >= 420) {
      result = count;
      count = 0;
    }
    if (jerk < .55f) high = false;
    if (jerk > .9f && !high && (!count || now-last >= 90)) {
      if (!count || jerk>peak) peak=jerk;
      high = true;
      last = now;
      if (++count == 3) {
        count = 0;
        locked = true;
        return 3;
      }
    }
    return result;
  }
};
