#pragma once
#include <stdint.h>

// Kleine Bewegungsabläufe statt Videobildern. Die ersten sechs laufen auch im Leerlauf.
enum class Motion : uint8_t { Wonder, Track, Shy, Roll, Nod, Peek, Excited, Nuzzle, Sad, Anxious, Shiver, Startle, Count };
struct Pose { float x=0, y=0, scale=1, upper=0, lower=0; };
namespace animation {
  struct Key { uint16_t ms; int8_t x, y; uint8_t scale, upper, lower; };
  struct Clip { const Key *keys; unsigned size; };
inline bool sample(const Clip &clip, float seconds, Pose &pose) {
  const float ms = seconds * 1000;
  for (unsigned i = 1; i < clip.size; ++i) {
    const Key &a = clip.keys[i-1], &b = clip.keys[i];
    if (ms >= b.ms) continue;
    float t = (ms - a.ms) / (b.ms - a.ms);
    t = t*t*(3-2*t);
    auto blend = [t](int x, int y) { return (x + (y-x)*t)*.01f; };
    pose.x = blend(a.x,b.x); pose.y = blend(a.y,b.y);
    pose.scale = blend(a.scale,b.scale);
    pose.upper = blend(a.upper,b.upper); pose.lower = blend(a.lower,b.lower);
    return true;
  }
  return false;
}

// Kurzes Zusammenziehen, dann verschiedene Blickbewegungen ohne Farbwechsel.
inline bool shakePose(unsigned index, float seconds, Pose &pose) {
  static const Key checkSides[] = {
    {0, 0, 0, 100, 0, 0},
    {150, -18, 31, 93, 22, 6},
    {380, 7, -90, 74, 0, 0},
    {600, 7, -90, 74, 0, 0},
    {865, 91, -18, 88, 0, 0},
    {1080, 91, -18, 88, 0, 0},
    {1350, -61, 5, 96, 0, 0},
    {1570, -61, 5, 96, 0, 0},
    {1920, 0, 0, 100, 0, 0}
  };
  static const Key lookAround[] = {
    {0, 0, 0, 100, 0, 0},
    {175, 43, 12, 105, 19, 8},
    {420, -81, -39, 77, 0, 0},
    {720, -81, -39, 77, 0, 0},
    {980, 0, -94, 86, 0, 0},
    {1210, 75, -41, 90, 0, 0},
    {1430, 46, 16, 104, 0, 0},
    {1630, -14, 8, 98, 0, 0},
    {1920, 0, 0, 100, 0, 0}
  };
  static const Key wobble[] = {
    {0, 0, 0, 100, 0, 0},
    {175, -22, 37, 96, 25, 4},
    {425, 70, -57, 81, 0, 0},
    {680, 70, -57, 81, 0, 0},
    {980, -65, 8, 91, 0, 0},
    {1220, 41, 20, 106, 0, 0},
    {1440, -24, -10, 98, 0, 0},
    {1660, 10, 4, 101, 0, 0},
    {1920, 0, 0, 100, 0, 0}
  };
  static const Clip variants[] = {
    {checkSides, sizeof(checkSides)/sizeof(Key)},
    {lookAround, sizeof(lookAround)/sizeof(Key)},
    {wobble, sizeof(wobble)/sizeof(Key)}
  };
  return sample(variants[index%3], seconds, pose);
}
}

inline bool sampleMotion(Motion id, float seconds, Pose &pose) {
  using animation::Key;
  using animation::Clip;
  static const Key Wonder[] = {
    {0, 0, 0, 100, 0, 0}, {160, 0, -55, 65, 0, 0}, {460, 0, -75, 121, 0, 0}, {900, 0, -60, 116, 0, 0}, {1230, 0, 0, 100, 0, 0}
  };
  static const Key Track[] = {
    {0, 0, 0, 100, 0, 0}, {250, -86, -40, 87, 0, 0}, {580, -20, -90, 87, 0, 0}, {840, 72, -36, 87, 0, 0}, {1110, 81, 31, 96, 0, 0}, {1350, 11, 45, 103, 0, 0}, {1530, 39, -60, 75, 0, 0}, {1860, 0, 0, 100, 0, 0}
  };
  static const Key Shy[] = {
    {0, 0, 0, 100, 0, 0}, {280, 62, 54, 112, 23, 5}, {950, 65, 48, 112, 23, 5}, {1090, 0, -42, 118, 9, 12}, {1370, 0, -42, 118, 9, 12}, {1590, 50, 45, 109, 19, 10}, {1920, 0, 0, 100, 0, 0}
  };
  static const Key Roll[] = {
    {0, 0, 0, 100, 0, 0}, {260, -88, 15, 94, 29, 0}, {480, -65, -63, 94, 21, 0}, {670, 0, -92, 94, 16, 0}, {850, 67, -59, 94, 21, 0}, {1100, 86, 8, 94, 29, 0}, {1490, 86, 8, 94, 29, 0}, {1820, 0, 0, 100, 0, 0}
  };
  static const Key Nod[] = {
    {0, 0, 0, 100, 0, 0}, {170, 0, -48, 107, 0, 8}, {340, 0, 60, 101, 16, 0}, {510, 0, -48, 107, 0, 8}, {680, 0, 60, 101, 16, 0}, {870, 0, -16, 108, 0, 17}, {1200, 0, 0, 100, 0, 0}
  };
  static const Key Peek[] = {
    {0, 0, 0, 100, 0, 0}, {300, -70, 0, 83, 32, 14}, {680, -70, 0, 83, 32, 14}, {860, 77, -20, 83, 32, 14}, {1300, 77, -20, 83, 32, 14}, {1480, 0, -20, 111, 0, 0}, {1810, 0, 0, 100, 0, 0}
  };
  static const Key Excited[] = {
    {0, 0, 0, 100, 0, 0}, {120, 0, 28, 76, 15, 0}, {320, -37, -62, 119, 0, 37}, {530, 0, 5, 96, 0, 15}, {730, 37, -72, 120, 0, 38}, {920, 0, 5, 99, 0, 16}, {1110, 0, -55, 117, 0, 32}, {1370, 0, -55, 117, 0, 32}, {1700, 0, 0, 100, 0, 0}
  };
  static const Key Nuzzle[] = {
    {0, 0, 0, 100, 0, 0}, {390, -54, -23, 108, 15, 43}, {810, 59, -32, 112, 12, 46}, {1260, -42, -23, 108, 15, 43}, {1700, 0, -27, 115, 8, 36}, {2030, 0, 0, 100, 0, 0}
  };
  static const Key Sad[] = {
    {0, 0, 0, 100, 0, 0}, {170, 0, -34, 86, 0, 0}, {540, 0, 68, 124, 27, 0}, {1310, 0, 68, 124, 27, 0}, {1530, -57, 37, 120, 19, 0}, {1780, -57, 37, 120, 19, 0}, {2050, 0, 72, 123, 30, 0}, {2380, 0, 0, 100, 0, 0}
  };
  static const Key Anxious[] = {
    {0, 0, 0, 100, 0, 0}, {130, 0, -25, 59, 0, 0}, {300, -89, -23, 64, 0, 0}, {580, -89, -23, 64, 0, 0}, {740, 86, 12, 68, 0, 0}, {960, 86, 12, 68, 0, 0}, {1120, -48, -41, 58, 0, 0}, {1280, 52, -41, 58, 0, 0}, {1500, 0, 44, 77, 13, 0}, {1830, 0, 0, 100, 0, 0}
  };
  static const Key Shiver[] = {
    {0, 0, 0, 100, 0, 0}, {160, 0, 25, 78, 18, 8}, {240, 34, 37, 78, 18, 8}, {325, -34, 13, 78, 18, 8}, {410, 34, 37, 78, 18, 8}, {495, -34, 13, 78, 18, 8}, {580, 34, 37, 78, 18, 8}, {665, -34, 13, 78, 18, 8}, {750, 34, 37, 78, 18, 8}, {835, -34, 13, 78, 18, 8}, {920, 34, 37, 78, 18, 8}, {1005, -34, 13, 78, 18, 8}, {1090, 34, 37, 78, 18, 8}, {1175, -34, 13, 78, 18, 8}, {1260, 34, 37, 78, 18, 8}, {1345, -34, 13, 78, 18, 8}, {1540, 0, 41, 85, 22, 10}, {1870, 0, 0, 100, 0, 0}
  };
  static const Key Startle[] = {
    {0, 0, 0, 100, 0, 0}, {120, 0, -72, 49, 0, 0}, {460, 0, -72, 49, 0, 0}, {660, -69, -38, 80, 0, 0}, {930, -69, -38, 80, 0, 0}, {1090, 46, -12, 89, 0, 0}, {1420, 0, 0, 100, 0, 0}
  };
  static const Clip clips[] = {
    {Wonder, sizeof(Wonder) / sizeof(Key)},
    {Track, sizeof(Track) / sizeof(Key)},
    {Shy, sizeof(Shy) / sizeof(Key)},
    {Roll, sizeof(Roll) / sizeof(Key)},
    {Nod, sizeof(Nod) / sizeof(Key)},
    {Peek, sizeof(Peek) / sizeof(Key)},
    {Excited, sizeof(Excited) / sizeof(Key)},
    {Nuzzle, sizeof(Nuzzle) / sizeof(Key)},
    {Sad, sizeof(Sad) / sizeof(Key)},
    {Anxious, sizeof(Anxious) / sizeof(Key)},
    {Shiver, sizeof(Shiver) / sizeof(Key)},
    {Startle, sizeof(Startle) / sizeof(Key)},
  };
  if ((unsigned)id >= (unsigned)Motion::Count) return false;
  return animation::sample(clips[(unsigned)id],seconds,pose);
}
