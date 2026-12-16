// eye_config.h – aus dem Starheart Augen-Simulator
// Im Simulator Werte einstellen, "Kopieren" drücken und diese Datei damit ersetzen.
#pragma once
#include <stdint.h>
struct EyeConfig {
  int   eyeRadiusX   = 164;   // px, Display 466 x 466
  int   eyeRadiusY   = 169;
  int   irisRadius   = 105;
  int   pupilRadius  = 64;
  int   gazeRange    = 44;    // max. Blickversatz in px
  float blinkEvery_s = 4.0;
  int   sleepAfter_s = 45;
  int   brightness   = 217;   // 0..255
  uint16_t colIris   = 0x3DFF;  // RGB565 #38b8ff
  uint16_t colWhite  = 0xFFFF;  // RGB565 #ffffff
  uint16_t colHeart  = 0xFAF2;  // RGB565 #ff5c93
};
