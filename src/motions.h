#pragma once
#include <stdint.h>

// Kleine Bewegungsabläufe statt Videobildern. Die ersten sechs laufen auch im Leerlauf.
enum class Motion : uint8_t { Wonder, Track, Shy, Roll, Nod, Peek, Excited, Nuzzle, Sad, Anxious, Shiver, Startle, Purr, Melt, ChinLift, Nestle, Tickle, Soothe, Boop, Inspect, SideEye, Glare, Sulky, Dodge, Skip, Rattle, Unsure, Float, Dangle, Invert, HangPeek, Lift, Hello, Land, Settle, Firefly, Drift, Listen, Recall, Doze, Horizon, Sneak, Breathe, Spark, Recharge, Spent, Yoohoo, Hiccup, Sneeze, Snow, Ghost, Fireworks, Valentine, Orbit, Hide, Daydream, Surprise, Stretch, Knock, Thinking, Suspicious, MeltAway, Peekaboo, Midnight, Count };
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
  static const Key Purr[] = {{0,0,0,100,0,0},{320,-40,-18,109,10,34},{660,24,-32,116,6,46},{990,-28,-20,112,8,39},{1340,17,-38,118,4,48},{1760,0,-21,111,8,32},{2200,0,0,100,0,0}};
  static const Key Melt[] = {{0,0,0,100,0,0},{250,0,-50,114,0,25},{790,28,40,122,30,39},{1460,34,48,118,34,40},{1850,0,20,110,21,24},{2400,0,0,100,0,0}};
  static const Key ChinLift[] = {{0,0,0,100,0,0},{190,0,30,94,9,0},{480,10,-71,119,0,45},{830,10,-71,119,0,45},{1150,-52,-35,114,4,30},{1510,0,-46,120,0,42},{1900,0,0,100,0,0}};
  static const Key Nestle[] = {{0,0,0,100,0,0},{400,-76,24,118,19,23},{880,-79,28,120,20,31},{1170,-35,-25,109,9,25},{1550,-67,8,115,18,37},{2070,0,0,100,0,0}};
  static const Key Tickle[] = {{0,0,0,100,0,0},{140,-54,8,81,0,4},{310,62,-42,110,0,42},{450,-47,-10,102,7,28},{660,40,-45,118,0,45},{990,0,-28,112,0,39},{1400,0,0,100,0,0}};
  static const Key Soothe[] = {{0,0,0,100,0,0},{430,0,40,105,36,12},{950,0,22,110,32,19},{1600,0,-35,117,8,34},{2000,0,-35,117,8,34},{2550,0,0,100,0,0}};
  static const Key Boop[] = {{0,0,0,100,0,0},{110,0,32,67,19,4},{300,0,-44,121,0,15},{590,0,-28,114,0,10},{990,0,0,100,0,0}};
  static const Key Inspect[] = {{0,0,0,100,0,0},{160,64,10,77,0,0},{380,74,28,89,8,0},{850,74,28,89,8,0},{1100,5,0,118,0,0},{1540,0,0,100,0,0}};
  static const Key SideEye[] = {{0,0,0,100,0,0},{230,84,1,98,32,3},{1040,84,1,98,32,3},{1240,53,-14,87,36,5},{1760,0,0,100,0,0}};
  static const Key Glare[] = {{0,0,0,100,0,0},{150,-22,27,76,41,8},{490,12,20,75,43,10},{1320,12,20,75,43,10},{1840,0,0,100,0,0}};
  static const Key Sulky[] = {{0,0,0,100,0,0},{340,-83,42,110,34,0},{1310,-83,42,110,34,0},{1490,7,20,96,24,0},{1660,-83,42,110,34,0},{2550,0,0,100,0,0}};
  static const Key Dodge[] = {{0,0,0,100,0,0},{100,-97,-20,78,8,0},{320,-92,-14,88,16,0},{640,60,22,101,21,0},{1120,0,0,100,0,0}};
  static const Key Skip[] = {{0,0,0,100,0,0},{140,0,40,89,14,0},{360,36,-82,113,0,33},{590,-24,22,94,7,8},{810,-40,-56,112,0,31},{1230,0,0,100,0,0}};
  static const Key Rattle[] = {{0,0,0,100,0,0},{150,70,13,83,0,0},{350,-63,5,89,0,0},{520,43,-18,94,0,4},{690,-24,-8,97,0,0},{960,0,0,100,0,0}};
  static const Key Unsure[] = {{0,0,0,100,0,0},{250,-44,26,104,18,9},{520,-44,26,104,18,9},{780,74,-33,81,0,0},{1240,74,-33,81,0,0},{1650,0,0,100,0,0}};
  static const Key Float[] = {{0,0,0,100,0,0},{240,17,-70,87,0,0},{660,-64,-24,99,0,7},{1090,49,34,107,12,0},{1580,0,0,100,0,0}};
  static const Key Dangle[] = {{0,0,0,100,0,0},{210,0,-99,76,0,0},{520,48,-77,104,0,8},{890,-42,-88,97,0,0},{1300,0,-100,109,0,6},{1760,0,0,100,0,0}};
  static const Key Invert[] = {{0,0,0,100,0,0},{180,0,46,79,15,0},{480,0,-100,116,0,16},{850,0,-75,103,0,0},{1180,0,-96,111,0,6},{1500,0,0,100,0,0}};
  static const Key HangPeek[] = {{0,0,0,100,0,0},{300,75,-80,92,0,0},{800,75,-80,92,0,0},{1060,-75,-80,92,0,0},{1560,-75,-80,92,0,0},{2010,0,0,100,0,0}};
  static const Key Lift[] = {{0,0,0,100,0,0},{140,0,72,83,10,0},{430,0,-66,122,0,8},{960,0,-61,118,0,12},{1400,0,0,100,0,0}};
  static const Key Hello[] = {{0,0,0,100,0,0},{240,62,-31,116,0,18},{490,0,20,105,9,0},{770,0,-41,115,0,34},{1230,0,0,100,0,0}};
  static const Key Land[] = {{0,0,0,100,0,0},{120,0,54,88,26,16},{310,0,-38,112,0,5},{540,0,20,99,9,0},{880,0,0,100,0,0}};
  static const Key Settle[] = {{0,0,0,100,0,0},{290,42,42,93,18,6},{560,17,20,109,14,8},{1040,0,-19,106,0,12},{1480,0,0,100,0,0}};
  static const Key Firefly[] = {{0,0,0,100,0,0},{190,-78,-32,87,0,0},{540,-46,-84,82,0,0},{770,-46,-84,82,0,0},{990,49,-52,78,0,0},{1300,72,34,92,0,0},{1530,12,0,113,0,0},{2010,0,0,100,0,0}};
  static const Key Drift[] = {{0,0,0,100,0,0},{660,52,-63,111,4,0},{1520,41,-71,116,5,0},{2100,-24,-50,108,7,0},{2780,0,0,100,0,0}};
  static const Key Listen[] = {{0,0,0,100,0,0},{200,-82,-7,91,0,0},{820,-82,-7,91,0,0},{960,-97,-28,78,0,0},{1630,-97,-28,78,0,0},{2110,0,0,100,0,0}};
  static const Key Recall[] = {{0,0,0,100,0,0},{440,33,46,105,20,0},{1010,33,46,105,20,0},{1160,0,-79,66,0,0},{1490,0,-64,117,0,17},{2020,0,0,100,0,0}};
  static const Key Doze[] = {{0,0,0,100,0,0},{650,0,42,110,42,0},{1070,0,60,115,52,0},{1250,0,-36,84,0,0},{1680,0,-26,99,0,0},{2260,0,0,100,0,0}};
  static const Key Horizon[] = {{0,0,0,100,0,0},{320,-91,5,90,14,0},{1710,91,5,90,14,0},{2010,91,5,90,14,0},{2400,0,0,100,0,0}};
  static const Key Sneak[] = {{0,0,0,100,0,0},{380,71,52,95,28,8},{910,71,52,95,28,8},{1090,-74,40,82,21,6},{1690,0,0,100,0,0}};
  static const Key Breathe[] = {{0,0,0,100,0,0},{740,0,-19,110,0,9},{1220,0,-19,110,0,9},{2130,0,19,96,12,0},{2850,0,0,100,0,0}};
  static const Key Spark[] = {{0,0,0,100,0,0},{130,0,24,75,9,0},{370,0,-75,120,0,37},{600,0,18,93,0,0},{840,0,-50,117,0,27},{1380,0,0,100,0,0}};
  static const Key Recharge[] = {{0,0,0,100,0,0},{520,0,52,105,38,0},{1140,0,-48,120,0,33},{1590,0,-48,120,0,33},{2140,0,0,100,0,0}};
  static const Key Spent[] = {{0,0,0,100,0,0},{510,-33,48,108,35,0},{1230,-33,65,115,51,0},{1460,0,4,98,23,0},{2010,0,56,113,43,0},{2790,0,0,100,0,0}};
  static const Key Yoohoo[] = {{0,0,0,100,0,0},{180,-62,-30,82,5,0},{420,48,-46,115,0,20},{610,48,-46,95,0,0},{810,48,-46,118,0,23},{1550,0,0,110,0,12},{2030,0,0,100,0,0}};
  static const Key Hiccup[] = {{0,0,0,100,0,0},{410,15,28,105,19,0},{500,14,-85,64,0,25},{680,0,6,109,0,0},{1310,0,0,100,0,0},{1410,-15,-90,65,0,27},{1600,-30,10,110,0,0},{2080,0,0,100,0,0}};
  static const Key Sneeze[] = {{0,0,0,100,0,0},{600,0,-38,119,23,19},{940,0,-62,122,32,14},{1090,0,88,68,57,24},{1300,0,-45,72,0,0},{2010,55,0,102,18,0},{2490,0,0,100,0,0}};
  static const Key Snow[] = {{0,0,0,100,0,0},{380,65,-89,76,0,0},{945,22,-34,94,0,0},{1500,47,25,109,0,0},{2070,-18,75,118,4,0},{2310,0,55,80,0,33},{2790,0,0,100,0,0}};
  static const Key Ghost[] = {{0,0,0,100,0,0},{400,91,5,86,24,0},{900,-88,3,83,22,0},{1090,0,-18,55,0,0},{1490,0,50,80,58,5},{2140,60,-14,109,24,0},{2620,0,0,100,0,0}};
  static const Key Fireworks[] = {{0,0,0,100,0,0},{410,-55,-80,80,0,0},{580,-55,-80,125,0,10},{1260,62,-88,68,0,0},{1420,62,-88,126,0,16},{1860,0,-40,113,0,23},{2340,0,0,100,0,0}};
  static const Key Valentine[] = {{0,0,0,100,0,0},{450,-58,30,110,8,7},{960,32,20,115,0,16},{1600,0,-12,120,0,42},{2100,0,-10,105,0,20},{2580,0,0,100,0,0}};
  static const Key Orbit[] = {{0,0,0,100,0,0},{200,92,0,95,0,0},{405,0,92,90,0,0},{610,-92,0,85,0,0},{815,0,-92,80,0,0},{1020,92,0,82,0,0},{1220,0,92,90,0,0},{1440,-92,0,95,0,0},{1800,0,-70,106,0,0},{2280,0,0,100,0,0}};
  static const Key Hide[] = {{0,0,0,100,0,0},{490,0,85,80,22,0},{960,0,80,90,35,0},{1510,55,-85,84,20,0},{1920,-50,-65,93,15,0},{2410,0,-42,110,0,13},{2890,0,0,100,0,0}};
  static const Key Daydream[] = {{0,0,0,100,0,0},{740,0,-52,115,8,0},{1730,0,-30,120,21,0},{1930,0,0,77,0,0},{2410,0,0,100,0,0}};
  static const Key Surprise[] = {{0,0,0,100,0,0},{155,0,0,58,0,0},{385,0,-55,114,0,5},{610,0,13,96,0,0},{1020,40,0,109,0,10},{1500,0,0,100,0,0}};
  static const Key Stretch[] = {{0,0,0,100,0,0},{430,0,40,113,36,13},{1130,0,-88,75,0,27},{1780,0,-84,83,0,25},{2280,0,22,118,22,10},{2760,0,0,100,0,0}};
  static const Key Knock[] = {{0,0,0,100,0,0},{150,0,-20,82,0,0},{235,0,37,122,15,4},{375,0,-22,82,0,0},{490,0,37,122,15,4},{820,0,0,94,0,0},{1300,0,0,100,0,0}};
  static const Key Thinking[] = {{0,0,0,100,0,0},{320,0,-50,75,13,0},{1890,0,-50,74,12,0},{2190,0,0,120,0,15},{2670,0,0,100,0,0}};
  static const Key Suspicious[] = {{0,0,0,100,0,0},{430,0,5,85,41,12},{1040,-97,8,84,39,14},{1360,-97,8,84,39,14},{2100,95,5,90,44,16},{2580,0,0,100,0,0}};
  static const Key MeltAway[] = {{0,0,0,100,0,0},{500,0,-10,109,9,15},{1640,0,67,118,30,18},{2180,0,72,97,46,16},{2560,0,-40,79,0,0},{3040,0,0,100,0,0}};
  static const Key Peekaboo[] = {{0,0,0,100,0,0},{310,0,30,95,53,18},{950,-70,-30,85,25,6},{1550,62,-55,88,22,8},{1830,0,0,110,0,23},{2310,0,0,100,0,0}};
  static const Key Midnight[] = {{0,0,0,100,0,0},{420,-80,-30,80,0,0},{970,0,-90,105,0,16},{1500,80,-30,83,0,0},{2200,0,0,120,0,34},{2680,0,0,100,0,0}};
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
    {Purr,sizeof(Purr)/sizeof(Key)},
    {Melt,sizeof(Melt)/sizeof(Key)},
    {ChinLift,sizeof(ChinLift)/sizeof(Key)},
    {Nestle,sizeof(Nestle)/sizeof(Key)},
    {Tickle,sizeof(Tickle)/sizeof(Key)},
    {Soothe,sizeof(Soothe)/sizeof(Key)},
    {Boop,sizeof(Boop)/sizeof(Key)},
    {Inspect,sizeof(Inspect)/sizeof(Key)},
    {SideEye,sizeof(SideEye)/sizeof(Key)},
    {Glare,sizeof(Glare)/sizeof(Key)},
    {Sulky,sizeof(Sulky)/sizeof(Key)},
    {Dodge,sizeof(Dodge)/sizeof(Key)},
    {Skip,sizeof(Skip)/sizeof(Key)},
    {Rattle,sizeof(Rattle)/sizeof(Key)},
    {Unsure,sizeof(Unsure)/sizeof(Key)},
    {Float,sizeof(Float)/sizeof(Key)},
    {Dangle,sizeof(Dangle)/sizeof(Key)},
    {Invert,sizeof(Invert)/sizeof(Key)},
    {HangPeek,sizeof(HangPeek)/sizeof(Key)},
    {Lift,sizeof(Lift)/sizeof(Key)},
    {Hello,sizeof(Hello)/sizeof(Key)},
    {Land,sizeof(Land)/sizeof(Key)},
    {Settle,sizeof(Settle)/sizeof(Key)},
    {Firefly,sizeof(Firefly)/sizeof(Key)},
    {Drift,sizeof(Drift)/sizeof(Key)},
    {Listen,sizeof(Listen)/sizeof(Key)},
    {Recall,sizeof(Recall)/sizeof(Key)},
    {Doze,sizeof(Doze)/sizeof(Key)},
    {Horizon,sizeof(Horizon)/sizeof(Key)},
    {Sneak,sizeof(Sneak)/sizeof(Key)},
    {Breathe,sizeof(Breathe)/sizeof(Key)},
    {Spark,sizeof(Spark)/sizeof(Key)},
    {Recharge,sizeof(Recharge)/sizeof(Key)},
    {Spent,sizeof(Spent)/sizeof(Key)},
    {Yoohoo,sizeof(Yoohoo)/sizeof(Key)},
    {Hiccup,sizeof(Hiccup)/sizeof(Key)},
    {Sneeze,sizeof(Sneeze)/sizeof(Key)},
    {Snow,sizeof(Snow)/sizeof(Key)},
    {Ghost,sizeof(Ghost)/sizeof(Key)},
    {Fireworks,sizeof(Fireworks)/sizeof(Key)},
    {Valentine,sizeof(Valentine)/sizeof(Key)},
    {Orbit,sizeof(Orbit)/sizeof(Key)},
    {Hide,sizeof(Hide)/sizeof(Key)},
    {Daydream,sizeof(Daydream)/sizeof(Key)},
    {Surprise,sizeof(Surprise)/sizeof(Key)},
    {Stretch,sizeof(Stretch)/sizeof(Key)},
    {Knock,sizeof(Knock)/sizeof(Key)},
    {Thinking,sizeof(Thinking)/sizeof(Key)},
    {Suspicious,sizeof(Suspicious)/sizeof(Key)},
    {MeltAway,sizeof(MeltAway)/sizeof(Key)},
    {Peekaboo,sizeof(Peekaboo)/sizeof(Key)},
    {Midnight,sizeof(Midnight)/sizeof(Key)},

  };
  static_assert(sizeof(clips)/sizeof(Clip)==(unsigned)Motion::Count,"Missing clip");
  if ((unsigned)id >= (unsigned)Motion::Count) return false;
  return animation::sample(clips[(unsigned)id],seconds,pose);
}
