// display.cpp – AMOLED über QSPI mit Arduino_GFX
// Das 1.43"-Board gibt es mit zwei Display-Treibern (SH8601 oder CO5300).
// Wie im Waveshare-Beispiel lesen wir vor dem Start die ID (Register 0xDA)
// per "Bit-Banging" aus und wählen danach den passenden Treiber.
// Beim CO5300 ist das Bild um 6 Pixel verschoben (Spalten-Offset 6).
#include "display.h"
#include "board.h"
#include <Arduino.h>
#include <Arduino_GFX_Library.h>

static Arduino_DataBus *s_bus = nullptr;
static Arduino_OLED *s_gfx = nullptr;
static uint8_t s_id = 0;

// ---- ID lesen (Nachbau von read_lcd_id_bsp.c aus dem Waveshare-Beispiel) ----
static void bbSend(uint8_t v) {
  for (int i = 0; i < 8; i++) {
    digitalWrite(PIN_LCD_D0, (v & 0x80) ? HIGH : LOW);
    v <<= 1;
    digitalWrite(PIN_LCD_SCK, LOW);
    digitalWrite(PIN_LCD_SCK, HIGH);
  }
}
static uint8_t bbRead() {
  uint8_t v = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(PIN_LCD_SCK, LOW);
    pinMode(PIN_LCD_D0, INPUT_PULLUP);
    delayMicroseconds(1);
    v = (v << 1) | (digitalRead(PIN_LCD_D0) ? 1 : 0);
    pinMode(PIN_LCD_D0, OUTPUT);
    digitalWrite(PIN_LCD_SCK, HIGH);
    delayMicroseconds(1);
  }
  return v;
}
static uint8_t readLcdId() {
  const int pins[] = {PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3, PIN_LCD_RST};
  for (int p : pins) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  delay(120);
  digitalWrite(PIN_LCD_RST, LOW);  delay(120);
  digitalWrite(PIN_LCD_RST, HIGH); delay(120);
  digitalWrite(PIN_LCD_CS, LOW);
  bbSend(0x03); bbSend(0x00); bbSend(0xDA); bbSend(0x00);   // "lies Register 0xDA"
  uint8_t id = bbRead();
  digitalWrite(PIN_LCD_CS, HIGH);
  return id;
}

namespace disp {

bool begin() {
  pinMode(PIN_LCD_EN, OUTPUT);
  digitalWrite(PIN_LCD_EN, HIGH);         // Display-Versorgung an
  delay(20);
  s_id = readLcdId();

  s_bus = new Arduino_ESP32QSPI(PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3);
  if (s_id == 0x86)
    s_gfx = new Arduino_SH8601(s_bus, PIN_LCD_RST, 0, LCD_W, LCD_H, 0, 0, 0, 0);
  else
    s_gfx = new Arduino_CO5300(s_bus, PIN_LCD_RST, 0, LCD_W, LCD_H, 6, 0, 6, 0);

  if (!s_gfx->begin(LCD_SPI_HZ)) return false;
  s_gfx->fillScreen(0x0000);
  return true;
}

uint8_t panelId() { return s_id; }
const char *panelName() { return s_id == 0x86 ? "SH8601" : "CO5300"; }

void setBrightness(uint8_t v) { if (s_gfx) s_gfx->setBrightness(v); }
void fill(uint16_t c) { if (s_gfx) s_gfx->fillScreen(c); }
void push(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t *px) {
  if (s_gfx) s_gfx->draw16bitRGBBitmap(x, y, px, w, h);
}
void sleep(bool off) {
  if (!s_gfx) return;
  if (off) s_gfx->displayOff(); else s_gfx->displayOn();
}

void testPattern() {
  const uint16_t cols[] = {0xF800, 0x07E0, 0x001F};   // rot, grün, blau
  for (uint16_t c : cols) { s_gfx->fillScreen(c); delay(350); }
  // Weißer Ring am Rand: sitzt er mittig, stimmt der Offset.
  s_gfx->fillScreen(0x0000);
  for (int r = 228; r <= 232; r++) s_gfx->drawCircle(LCD_W / 2, LCD_H / 2, r, 0xFFFF);
  s_gfx->fillCircle(LCD_W / 2, 40, 12, 0xF800);   // roter Punkt = "oben" (Drehung prüfen)
  delay(1500);
  s_gfx->fillScreen(0x0000);
}

}  // namespace disp
