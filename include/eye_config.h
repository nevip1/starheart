// eye_config.h – aus dem Starheart Augen-Simulator
// Im Simulator Werte einstellen, "Kopieren" drücken und diese Datei damit ersetzen.
#pragma once
#include <stdint.h>
struct EyeConfig {
  int   eyeRadiusX   = 150;   // px, Display 466 x 466
  int   eyeRadiusY   = 168;
  int   irisRadius   = 92;
  int   pupilRadius  = 44;
  int   gazeRange    = 44;    // max. Blickversatz in px
  float blinkEvery_s = 4.0;
  int   sleepAfter_s = 45;
  int   brightness   = 217;   // 0..255
  uint16_t colIris   = 0x8AFC;  // RGB565 #8f5fe0
  uint16_t colWhite  = 0xFFBF;  // RGB565 #fbf6ff
  uint16_t colHeart  = 0xFAF2;  // RGB565 #ff5c93
};
