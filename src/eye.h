// eye.h – Starhearts Auge: Zustände + Zeichnen (ohne Arduino-Abhängigkeit,
// damit es auch auf dem PC getestet werden kann: tools/render_test.cpp)
#pragma once
#include <stdint.h>
#include "eye_config.h"
#include "personality.h"
#include "companion.h"
#include "pack.h"
#include "sleep_motion.h"

enum class Mood : uint8_t { AWAKE, LOVE, SHAKE, DIZZY, MAD, SLEEPY, SLEEP };
const char *moodName(Mood m);
void eyeSeed(uint32_t seed);

struct Rect { int16_t x0, y0, x1, y1; bool empty() const { return x1 < x0 || y1 < y0; } };

class Eye {
public:
  explicit Eye(const EyeConfig &cfg);

  // Eingaben (Koordinaten im Augen-Bild, 0..465; Neigung -1..1)
  Personality personality;
  Memories memory;
  Calendar clock;
  Pack pack;
  void contact();
  void stir();
  float depth()const{return st_==Mood::SLEEP?rest::curve(stT_/180):0;}
  bool peeking()const{return peek_>0;}
  void restore(){personality.irritation=memory.mood/255.f;}
  void petEnd(float side,float speed);
  void pokeSide(int side);
  void circle(int direction);
  void visit(bool present);
  void presence(bool here){near_=here;}
  bool hiding()const{return motion_==Motion::Hide;}
  void gravity(float x,float y){gravX_=x;gravY_=y;}
  void returnHome(uint32_t seconds);
  void unplug();
  bool settled()const{return st_==Mood::AWAKE&&motion_==Motion::Count&&!tiltOn_&&petLevel_==0&&woozy_==0&&!waking_&&!looking_&&wink_==0;}
  Motion current()const{return motion_;}
  void playPack(){if(pack.count){react(Motion::Track);custom_=true;mirror_=1;tempo_=1;}}
  void respond(Cue cue);
  void power(bool charging,bool low);
  void battery(int percent);    // -1 = unknown or on the cable
  void stroke(float pixels);
  void finishPet();
  float comfort() const { return petLevel_; }
  void tap();                    // antippen -> verliebt
  void react(Motion motion);
  void cancelMotion() { custom_=false; motion_ = Motion::Count; nextAct_ = 6; }
  void dizzy();
  void hanging(){hangSignal_=.16f;}
  float woozy() const {return woozy_;}
  void shake(float strength=.45f);                  // geschüttelt -> eine von drei Reaktionen
  void poke();                   // irgendeine Bewegung/Berührung: weckt auf
  void driveShake(float strength);
  bool noSleep=false;
  void forceSleepy();
  void hide(){setMood(Mood::SLEEP);}
  void dreamNow();
  bool dreaming() const { return st_==Mood::SLEEP && dreamT_<4.8f; }
  unsigned dreamStyle() const {return dreamStyle_;}
  unsigned sleepStyle() const {return sleepStyle_;}
  void setTilt(bool active, float x, float y);

  void update(float dt);
  void configure(const EyeConfig &cfg) { c_.brightness=cfg.brightness; c_.sleepAfter_s=cfg.sleepAfter_s; c_.colIris=cfg.colIris; c_.colWhite=cfg.colWhite; }

  Mood mood() const { return st_; }
  float brightness() const;      // 0..1, für die Display-Helligkeit
  bool wantsBuzz() { bool b = buzz_; buzz_ = false; return b; }

  // Bereich (logische Pixel), in dem sich etwas zeigt
  Rect contentRect() const;
  void debugState(char *buf, int n) const;   // Zustand des schnellen Zeichners als Text
  // Grenzen der beiden Lidkanten und der deckenden Pupillen.
  bool lidBands(Rect &upper, Rect &lower) const;
  Rect solidCore(int e) const;
  // Ein Pixel (logische Koordinaten) als RGB565
  uint16_t shade(int x, int y) const;
  // Pro Frame einmal aufrufen, bevor shade() benutzt wird
  void prepare();
  void prepareZ(); // only when shape and overlay are unchanged
  // Fingerabdruck des Bildes: gleich = nichts hat sich bewegt, Neuzeichnen unnötig
  uint32_t visualKey() const;
  // Fingerabdrücke einzelner Bildteile (gleich = dieser Teil hat sich nicht verändert):
  uint32_t outlineKey() const;
  static constexpr int TILE = 16, GRID = (466+TILE-1)/TILE;
  struct Coverage { uint8_t cells[GRID][GRID]; };
  bool classify(Coverage &map) const;
  uint32_t shapeKey() const;     // Lider, Stimmung -> ändert sich: alles neu zeichnen
  uint32_t overlayKey() const;   // Blick, Pupille, Herz, Spirale -> nur overlayRect()
  uint32_t zKey() const;         // Schlaf-Zs -> nur zRect()
  Rect zRect() const;
  // Bereich um Pupille/Herz/Spirale eines Auges (0 = links, 1 = rechts)
  Rect overlayRect(int eye) const;
  // Schnell: eine Zeile (logische Koordinaten x0..x1) zeichnen; out[k*step] = Pixel k
  void renderRow(int y, int x0, int x1, uint16_t *out, int step) const;
  void renderFast(int y, int x0, int x1, uint16_t *out, int step) const;   // fast path, no Zs or sleep line
  // Vorberechnete Teile anlegen (Spirale, Herz). Einmal beim Start aufrufen.
  bool buildSprites();

private:
  void setMood(Mood m);
  float orbitY_=0,apart_=0,peek_=0,peekCool_=0,away_=0;
  int lastPet_=0,repeats_=0;
  bool reunion_=false;
  Spring outerX_,outerY_,pupilX_,pupilY_;
  bool custom_=false,asked_=false,near_=false;
  float quiet_=0,rare_=80,wakeDebt_=0,grump_=0,wink_=0,winkTime_=0,shiftTime_=0;
  int winkSide_=0,shift_=0;
  float petTarget_=0, petLevel_=0, tempo_=1, mirror_=1, protect_=0;
  float petGrace_=0, petPhase_=0, close_=0, bob_=0;
  float leanX_=0,leanY_=0;
  rest::Dream dream_;
  unsigned sleepStyle_=3,dreamStyle_=5;
  float dreamT_=5,nextDream_=60,dreamSide_=1,nextZ_=0;
  Pose startPose_;
  Motion motion_ = Motion::Count;
  Motion longLast_[2]={Motion::Count,Motion::Count};
  // Life layer: breathing, hovering, wandering gaze; per-play variation.
  float gravX_=0,gravY_=0,driftAimX_=0,driftAimY_=0,hideTime_=0;
  float life_=0,lifeT_=0,breath_=0,restX_=0,restY_=0;
  float ampX_=1,ampY_=1;
  float notice_=0,bored_=0,pupil_=1;
  bool idlePlay_=false;
  // Annoyance: tap spam, the fed-up fume, the silent treatment, making up.
  float taps_=0,sulkT_=0;
  bool sulkPending_=false,makeUp_=false,fume_=false;
  Motion annoyLast_[2]={Motion::Count,Motion::Count};
  Motion pickAnnoyed(const Motion *list,unsigned n);
  void makeUp();
  void sulk();
  unsigned fumeStyle_=0;
  // Battery: asks for the charger below 30 %.
  int hunger_=-1;
  bool pleaded_=false;
  float nextPlead_=8;
  Motion boredLast_[2]={Motion::Count,Motion::Count};
  void vary();
  float elapsed_ = 0, nextAct_ = 6, scale_ = 1;
  EyeConfig c_;
  Mood st_ = Mood::AWAKE;
  float stT_ = 0, idle_ = 0;
  // animierte Werte
  float gx_ = 0, gy_ = 0, tx_ = 0, ty_ = 0;
  float hangSignal_=0,hangTime_=0,woozy_=0;
  float lid_ = 0, low_ = 0, heart_ = 0, dz_ = 0, mad_ = 0, spin_ = 0, dim_ = 1;
  float followX_ = 0, followY_ = 0, flex_ = 0;
  float squash_=0, lagX_=0, lagY_=0;
  float pupilRatio_=1;
  float pupilEdgeScale(float fy2) const;
  float driftX_ = 0, driftY_ = 0, zoom_ = 1;
  uint8_t shakeIndex_ = 2;
  float impact_=0, hold_=0, duration_=0, power_=0;
  float phase_=0, pace_=1, bias_=0, direction_=1;
  float glanceIn_ = 1.5f;
  bool looking_ = false, secondLook_ = false, waking_ = false;
  Rect zBounds_ = {0, 0, -1, -1};
  bool tiltOn_ = false; float tiltX_ = 0, tiltY_ = 0;
  bool buzz_ = false;
  float madSide_ = 1;
  struct Z { float x, y, t, s; bool on; } zs_[6] = {};

  // pro Frame vorberechnet
  struct Pre {
    int split;
    float ox, oy, rx, ry, ix, iy, R, pr, eIn2, eOut2, irx, iry;
    float lidY0, lidYc, madDip, lowY0, lowYc;
    bool lowOn, heartOn, spiralOn, lineOn;
    float hcx, htipY, hk, heartA, spiralA, pupilA, lineA;
    float spin;
    float white[3], iris[3], irisL[3], heartC[3];
  } p_{};
  struct Glyph { float x,y,h,width,alpha; } glyphs_[6];
  int glyphCount_=0;
  struct ArcSample { float y,norm; } arc_[466];
  float lidMin_=0,dreamOffset_=0,dreamBump_=0;
  bool spansReady_=false;

  // --- Beschleunigung (alles einmalig bzw. pro Bild vorberechnet) ---
  void buildSpans();
  struct Span { int16_t o0, o1, i0, i1; };  // pro Zeile: außen = Rand, innen = sicher im Auge
  Span spans_[466][2];
  float ylid_[466], ylow_[466];
  float ylidMax_[2], ylowMin_[2];          // je Auge: unterhalb/oberhalb davon berührt kein Lid die Zeile             // Ober-/Unterlid-Höhe pro Spalte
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
