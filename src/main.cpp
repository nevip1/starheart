// Starheart – Firmware V1
// Auge blinzelt, schaut sich um, folgt der Neigung, Herz beim Antippen,
// schwindelig + danach sauer beim Schütteln, wird müde und schläft ein.
//
// Serielle Befehle (VS Code: Stecker-Symbol "Serial Monitor", 115200 Baud):
//   t = antippen   s = schütteln   z = müde   i = Sensorwerte   r0..r3 = Drehung testen
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include "board.h"
#include "eye_config.h"
#include "eye.h"
#include "display.h"
#include "inputs.h"

static EyeConfig CFG;
static Eye eye(CFG);
static uint8_t rot = SCREEN_ROTATION;
static uint16_t *fb = nullptr;          // Bildpuffer im PSRAM (nur der benutzte Ausschnitt)
static bool hasTouch = false, hasImu = false;

// ---------- Drehung: Display-Pixel <-> Augen-Pixel ----------
static inline void physToLog(int px, int py, int &lx, int &ly) {
  switch (rot & 3) {
    case 0: lx = px; ly = py; break;
    case 1: lx = py; ly = LCD_W - 1 - px; break;
    case 2: lx = LCD_W - 1 - px; ly = LCD_H - 1 - py; break;
    default: lx = LCD_W - 1 - py; ly = px; break;
  }
}
static inline void logToPhys(int lx, int ly, int &px, int &py) {
  switch (rot & 3) {
    case 0: px = lx; py = ly; break;
    case 1: px = LCD_W - 1 - ly; py = lx; break;
    case 2: px = LCD_W - 1 - lx; py = LCD_H - 1 - ly; break;
    default: px = ly; py = LCD_W - 1 - lx; break;
  }
}
static Rect toPhys(const Rect &r) {
  int ax, ay, bx, by;
  logToPhys(r.x0, r.y0, ax, ay); logToPhys(r.x1, r.y1, bx, by);
  Rect p = {(int16_t)min(ax, bx), (int16_t)min(ay, by), (int16_t)max(ax, bx), (int16_t)max(ay, by)};
  // AMOLED will gerade Startpunkte und gerade Breiten
  p.x0 &= ~1; p.y0 &= ~1; p.x1 |= 1; p.y1 |= 1;
  if (p.x1 > LCD_W - 1) p.x1 = LCD_W - 1;
  if (p.y1 > LCD_H - 1) p.y1 = LCD_H - 1;
  return p;
}
static Rect unite(const Rect &a, const Rect &b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  Rect r;
  r.x0 = a.x0 < b.x0 ? a.x0 : b.x0; r.y0 = a.y0 < b.y0 ? a.y0 : b.y0;
  r.x1 = a.x1 > b.x1 ? a.x1 : b.x1; r.y1 = a.y1 > b.y1 ? a.y1 : b.y1;
  return r;
}

// ---------- Zeichnen auf beiden Prozessorkernen ----------
static Rect s_job;
static int s_split;
static SemaphoreHandle_t s_go, s_done;

static void renderRows(const Rect &r, int ya, int yb) {
  const int w = r.x1 - r.x0 + 1;
  for (int y = ya; y <= yb; y++) {
    uint16_t *row = fb + (y - r.y0) * w;
    for (int x = r.x0; x <= r.x1; x++) {
      int lx, ly; physToLog(x, y, lx, ly);
      row[x - r.x0] = eye.shade(lx, ly);
    }
  }
}
static void workerTask(void *) {
  for (;;) {
    xSemaphoreTake(s_go, portMAX_DELAY);
    renderRows(s_job, s_split, s_job.y1);
    xSemaphoreGive(s_done);
  }
}
static Rect s_prev = {0, 0, -1, -1};
static uint32_t s_lastKey = 0;
static bool s_force = true;                  // nach Drehung/Aufwachen: sicher neu zeichnen
static uint32_t s_tRender = 0, s_tPush = 0;  // Zeitmessung (µs, Summe seit letzter Ausgabe)
// Gibt true zurück, wenn wirklich gezeichnet wurde.
static bool drawFrame() {
  eye.prepare();
  uint32_t key = eye.visualKey();
  if (!s_force && key == s_lastKey) return false;   // nichts bewegt sich: Bild bleibt stehen
  s_lastKey = key; s_force = false;
  uint32_t t0 = micros();
  Rect now = toPhys(eye.contentRect());
  Rect r = unite(now, s_prev);              // auch das alte Gebiet überschreiben (Reste löschen)
  s_prev = now;
  s_job = r;
  s_split = r.y0 + ((r.y1 - r.y0 + 1) / 2);
  xSemaphoreGive(s_go);                      // Kern 0: untere Hälfte
  renderRows(r, r.y0, s_split - 1);          // Kern 1: obere Hälfte
  xSemaphoreTake(s_done, portMAX_DELAY);
  uint32_t t1 = micros();
  disp::push(r.x0, r.y0, r.x1 - r.x0 + 1, r.y1 - r.y0 + 1, fb);
  s_tRender += t1 - t0; s_tPush += micros() - t1;
  return true;
}

// ---------- Eingaben ----------
static void handleTouch() {
  static bool down = false, dragged = false, wasAsleep = false;
  static int16_t sx, sy; static uint32_t t0;
  int16_t x, y;
  bool on = hasTouch && touch::read(x, y);
  if (on) {
    int lx, ly; physToLog(x, y, lx, ly);
    if (!down) {
      down = true; dragged = false; sx = x; sy = y; t0 = millis();
      wasAsleep = eye.mood() == Mood::SLEEP;   // aus dem Schlaf: erst nur aufwachen
      eye.poke();
    }
    if (abs(x - sx) + abs(y - sy) > 16) dragged = true;
    if (dragged) {                           // Finger ziehen: Auge schaut hinterher
      float gx = (lx - 233) / 170.0f, gy = (ly - 233) / 170.0f, m = sqrtf(gx * gx + gy * gy);
      if (m > 1) { gx /= m; gy /= m; }
      eye.setTilt(true, gx, gy);
      eye.poke();
    }
  } else if (down) {
    down = false;
    eye.setTilt(false, 0, 0);
    if (!dragged && !wasAsleep && millis() - t0 < 700) eye.tap();
  }
}

static float g_ax, g_ay, g_az;                // letzte Messung (für "i")
static void handleImu(float dt) {
  if (!hasImu) return;
  static bool init = false;
  static float fx, fy, fz, rx, ry, rz;      // fx = schnell geglättet, rx = Ruhelage (langsam)
  static uint32_t jolts[4] = {0}; static uint8_t ji = 0; static uint32_t lastJolt = 0;
  float ax, ay, az;
  if (!imu::read(ax, ay, az)) return;
#if IMU_SWAP_XY
  { float t = ax; ax = ay; ay = t; }
#endif
#if IMU_FLIP_X
  ax = -ax;
#endif
#if IMU_FLIP_Y
  ay = -ay;
#endif
  g_ax = ax; g_ay = ay; g_az = az;
  if (!init) { fx = rx = ax; fy = ry = ay; fz = rz = az; init = true; }

  // Ruck = Abweichung von der geglätteten Lage
  float jx = ax - fx, jy = ay - fy, jz = az - fz, jerk = sqrtf(jx * jx + jy * jy + jz * jz);
  float kf = 1 - expf(-dt * 12), kr = 1 - expf(-dt * 0.35f);
  fx += (ax - fx) * kf; fy += (ay - fy) * kf; fz += (az - fz) * kf;
  rx += (fx - rx) * kr; ry += (fy - ry) * kr; rz += (fz - rz) * kr;

  uint32_t now = millis();
  if (jerk > 0.15f) eye.poke();              // hochgehoben / bewegt: aufwachen
  if (jerk > 0.9f && now - lastJolt > 90) {  // kräftiger Ruck
    lastJolt = now; jolts[ji++ & 3] = now;
    int n = 0; for (uint32_t t : jolts) if (t && now - t < 1200) n++;
    if (n >= 3) { eye.shake(); memset(jolts, 0, sizeof(jolts)); }
  }

  // Neigung gegenüber der Ruhelage -> Blick (kehrt nach ein paar Sekunden zur Mitte zurück)
  float vx = (fx - rx) / 0.35f, vy = (fy - ry) / 0.35f, lx, ly;
  switch (rot & 3) {                         // Sensor dreht mit dem Board mit
    case 0: lx = vx; ly = vy; break;
    case 1: lx = vy; ly = -vx; break;
    case 2: lx = -vx; ly = -vy; break;
    default: lx = -vy; ly = vx; break;
  }
  float m = sqrtf(lx * lx + ly * ly);
  static bool tilting = false;
  if (m > 0.35f) { if (m > 1) { lx /= m; ly /= m; } eye.setTilt(true, lx, ly); tilting = true; }
  else if (tilting) { eye.setTilt(false, 0, 0); tilting = false; }
}

static void handleSerial() {
  static char last = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (last == 'r' && c >= '0' && c <= '3') {
      rot = c - '0'; disp::fill(0); s_prev = {0, 0, -1, -1}; s_force = true;
      Serial.printf("Drehung = %d (in board.h als SCREEN_ROTATION eintragen)\n", rot);
    } else if (c == 't') eye.tap();
    else if (c == 's') eye.shake();
    else if (c == 'z') eye.forceSleepy();
    else if (c == 'i') Serial.printf("IMU ax=%.2f ay=%.2f az=%.2f g | Stimmung: %s\n", g_ax, g_ay, g_az, moodName(eye.mood()));
    last = c;
  }
}

// ---------- Start ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n*** Starheart startet ***");
  eyeSeed(esp_random());

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  if (!disp::begin()) Serial.println("FEHLER: Display startet nicht");
  Serial.printf("Display-Treiber: %s (ID 0x%02X)\n", disp::panelName(), disp::panelId());
  disp::setBrightness(CFG.brightness);
  disp::testPattern();

  hasTouch = touch::begin();
  hasImu = imu::begin();
  motor::begin();
  Serial.printf("Touch: %s | Bewegungssensor: %s | PSRAM frei: %u kB\n",
                hasTouch ? "ok" : "FEHLT", hasImu ? "ok" : "FEHLT", (unsigned)(ESP.getFreePsram() / 1024));

  fb = (uint16_t *)heap_caps_malloc(LCD_W * LCD_H * 2, MALLOC_CAP_SPIRAM);
  if (!fb) Serial.println("FEHLER: kein PSRAM fuer den Bildpuffer");
  s_go = xSemaphoreCreateBinary();
  s_done = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore(workerTask, "render", 4096, nullptr, 5, nullptr, 0);
  motor::buzz(60, 160);                      // "Hallo"
  Serial.println("Befehle: t=antippen s=schuetteln z=muede i=Sensoren r0..r3=Drehung");
}

void loop() {
  static uint32_t last = micros(), lastFrame = 0, statT = 0, frames = 0;
  static uint8_t curBright = 0;
  static Mood lastMood = Mood::AWAKE;
  static uint32_t sleepSince = 0; static bool screenOff = false;

  uint32_t now = micros();
  float dt = (now - last) / 1e6f; last = now;
  if (dt > 0.05f) dt = 0.05f;

  handleSerial();
  handleTouch();
  handleImu(dt);

  // Lange geschlafen -> Display ganz aus (spart Akku). Bewegung/Berührung weckt.
  if (eye.mood() == Mood::SLEEP) {
    if (!sleepSince) sleepSince = millis();
    if (!screenOff && millis() - sleepSince > 10UL * 60 * 1000) { disp::setBrightness(0); disp::sleep(true); screenOff = true; }
  } else {
    sleepSince = 0;
    if (screenOff) { disp::sleep(false); screenOff = false; curBright = 0; s_force = true; }
  }

  eye.update(dt);
  if (eye.wantsBuzz()) motor::buzz(eye.mood() == Mood::DIZZY ? 220 : 70);
  motor::update();

  if (eye.mood() != lastMood) { lastMood = eye.mood(); Serial.printf("Stimmung: %s\n", moodName(lastMood)); }

  if (screenOff) { delay(100); return; }

  uint8_t b = (uint8_t)(eye.brightness() * 255);
  if (abs((int)b - (int)curBright) > 2) { disp::setBrightness(b); curBright = b; }

  // Bildrate: wach 30 fps, schlafend 10 fps
  uint32_t frameUs = eye.mood() == Mood::SLEEP ? 100000 : 33333;
  if (fb && now - lastFrame >= frameUs) {
    lastFrame = now;
    if (drawFrame()) frames++;
  }
  if (millis() - statT > 5000) {
    if (statT) {
      float n = frames ? frames : 1;
      Serial.printf("%.1f Bilder/s | zeichnen %.1f ms, senden %.1f ms pro Bild | %s\n",
                    frames / 5.0f, s_tRender / n / 1000.0f, s_tPush / n / 1000.0f, moodName(eye.mood()));
    }
    statT = millis(); frames = 0; s_tRender = s_tPush = 0;
  }
}
