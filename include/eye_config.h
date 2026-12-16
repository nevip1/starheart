// eye_config.h – aus dem Starheart Augen-Simulator
// Im Simulator Werte einstellen, "Kopieren" drücken und diese Datei damit ersetzen.
#pragma once
#include <stdint.h>
struct EyeConfig {
  int   eyeRadiusX   = 93;   // px, Display 466 x 466
  int   eyeRadiusY   = 107;
  int   irisRadius   = 73; // Spiralradius
  int   pupilRadius  = 49;
  int   gazeRange    = 18;    // max. Blickversatz in px
  float blinkEvery_s = 4.0;
  int   sleepAfter_s = 45;
  int   brightness   = 217;   // 0..255
  uint16_t colIris   = 0x1372;  // RGB565 #106c90
  uint16_t colWhite  = 0x0000;  // Pupillen #000000
  uint16_t colHeart  = 0xFAF2;  // RGB565 #ff5c93
};
