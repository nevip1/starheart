// display.h – AMOLED-Ansteuerung (erkennt SH8601 oder CO5300 automatisch)
#pragma once
#include <stdint.h>

namespace disp {
bool begin();                       // Display an, Treiber erkennen, starten
uint8_t panelId();                  // 0x86 = SH8601, sonst CO5300
const char *panelName();
void setBrightness(uint8_t v);      // 0..255 (echte AMOLED-Helligkeit, spart Strom)
void fill(uint16_t c);
void push(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t *pixels);
void sleep(bool off);               // Display ganz aus / wieder an
void testPattern();                 // Farben + Kreis zum Prüfen beim ersten Start
}
