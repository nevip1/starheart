// eye.h – Starhearts Auge: Zustände + Zeichnen (ohne Arduino-Abhängigkeit,
// damit es auch auf dem PC getestet werden kann: tools/render_test.cpp)
#pragma once
#include <stdint.h>
#include "eye_config.h"

enum class Mood : uint8_t { AWAKE, LOVE, DIZZY, MAD, SLEEPY, SLEEP };
const char *moodName(Mood m);
void eyeSeed(uint32_t seed);

struct Rect { int16_t x0, y0, x1, y1; bool empty() const { return x1 < x0 || y1 < y0; } };

class Eye {
public:
  explicit Eye(const EyeConfig &cfg);

  // Eingaben (Koordinaten im Augen-Bild, 0..465; Neigung -1..1)
  void tap();                    // antippen -> verliebt
  void shake();                  // geschüttelt -> schwindelig -> sauer
  void poke();                   // irgendeine Bewegung/Berührung: weckt auf
  void forceSleepy();
  void setTilt(bool active, float x, float y);

  void update(float dt);

  Mood mood() const { return st_; }
  float brightness() const;      // 0..1, für die Display-Helligkeit
  bool wantsBuzz() { bool b = buzz_; buzz_ = false; return b; }

  // Bereich (logische Pixel), in dem sich etwas zeigt
  Rect contentRect() const;
  // Nur im einfachen Zustand bewegt sich ausschließlich die obere Lidkante.
  bool lidBand(Rect &band) const {
    if (low_ != 0 || mad_ != 0 || zAny_ || p_.lineOn || st_ == Mood::SLEEP) return false;
    band = contentRect();
    float lo = ylid_[band.x0], hi = lo;
    for (int x = band.x0 + 1; x <= band.x1; ++x) {
      if (ylid_[x] < lo) lo = ylid_[x];
      if (ylid_[x] > hi) hi = ylid_[x];
    }
    band.y0 = (int16_t)lo - 2;
    band.y1 = (int16_t)hi + 2;
    return true;
  }
  // Ein Pixel (logische Koordinaten) als RGB565
  uint16_t shade(int x, int y) const;
  // Pro Frame einmal aufrufen, bevor shade() benutzt wird
  void prepare();
  // Fingerabdruck des Bildes: gleich = nichts hat sich bewegt, Neuzeichnen unnötig
  uint32_t visualKey() const;
  // Fingerabdrücke einzelner Bildteile (gleich = dieser Teil hat sich nicht verändert):
  uint32_t shapeKey() const;     // Lider, Stimmung -> ändert sich: alles neu zeichnen
  uint32_t overlayKey() const;   // Blick, Pupille, Herz, Spirale -> nur overlayRect()
  uint32_t zKey() const;         // Schlaf-Zs -> nur zRect()
  Rect zRect() const;
  // Bereich um Pupille/Herz/Spirale eines Auges (0 = links, 1 = rechts)
  Rect overlayRect(int eye) const;
  // Schnell: eine Zeile (logische Koordinaten x0..x1) zeichnen; out[k*step] = Pixel k
  void renderRow(int y, int x0, int x1, uint16_t *out, int step) const;
  // Vorberechnete Teile anlegen (Spirale, Herz). Einmal beim Start aufrufen.
  bool buildSprites();

private:
  void setMood(Mood m);
  EyeConfig c_;
  Mood st_ = Mood::AWAKE;
  float stT_ = 0, idle_ = 0;
  // animierte Werte
  float gx_ = 0, gy_ = 0, tx_ = 0, ty_ = 0;
  float lid_ = 0, low_ = 0, heart_ = 0, dz_ = 0, mad_ = 0, spin_ = 0, dim_ = 1;
  float glanceIn_ = 1.5f;
  bool looking_ = false, secondLook_ = false, waking_ = false;
  Rect zBounds_ = {0, 0, -1, -1};
  bool tiltOn_ = false; float tiltX_ = 0, tiltY_ = 0;
  bool buzz_ = false;
  float madSide_ = 1;
  struct Z { float x, y, t, s; bool on; } zs_[6] = {};

  // pro Frame vorberechnet
  struct Pre {
    float ox, oy, rx, ry, ix, iy, R, pr, eIn2, eOut2, irx, iry;
    float lidY0, lidYc, madDip, lowY0, lowYc;
    bool lowOn, heartOn, spiralOn, lineOn;
    float hcx, htipY, hk, heartA, spiralA, pupilA, lineA;
    float spin;
    float white[3], iris[3], irisL[3], heartC[3];
  } p_;

  // --- Beschleunigung (alles einmalig bzw. pro Bild vorberechnet) ---
  float e2At(int x, int y) const;          // Lage eines Pixels relativ zur Augen-Ellipse
  void buildSpans();
  struct Span { int16_t o0, o1, i0, i1; };  // pro Zeile: außen = Rand, innen = sicher im Auge
  Span spans_[466][2];
  float ylid_[466], ylow_[466];             // Ober-/Unterlid-Höhe pro Spalte
  uint16_t irisD_[16];                      // Irisfarbe fertig gedithert (4x4)
  bool zAny_ = false;

  // --- vorberechnete Teile ---
  struct Mask { int16_t x0, y0, w, h; uint8_t *a; };   // Deckkraft 0..255, relativ zur Irismitte
  static const int SPIRAL_STEPS = 32, HEART_SIZES = 20;
  Mask spiral_[SPIRAL_STEPS] = {};
  Mask heartM_[HEART_SIZES] = {};
  float heartS0_ = 0, heartS1_ = 1;
  bool sprites_ = false;
  // pro Bild
  int16_t ax_[2] = {0, 0}, ay_ = 0;                    // Irismitte (gerundet) je Auge
  float af_[2] = {0, 0}, ayf_ = 0;                     // Irismitte (genau) je Auge
  const Mask *curSpiral_ = nullptr, *curHeart_ = nullptr;
  float prr_ = 0;                                      // aktueller Pupillenradius
  uint16_t pupilD_[16];
  float heartScale() const;
};
