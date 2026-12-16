// eye.cpp – Zustände und Zeichnen des Auges
// Gleiche Logik wie der Browser-Simulator (sim/index.html), nur in C++.
// Jeder Pixel wird einzeln berechnet (mit weichen Kanten), so braucht es
// keinen Bildspeicher und kann direkt in Streifen ans Display gehen.
#include "eye.h"
#include <math.h>

static const float PI_F = 3.14159265f;
static const float CX = 233.0f;   // Mitte des 466er Displays

const char *moodName(Mood m) {
  switch (m) {
    case Mood::AWAKE:  return "wach";
    case Mood::LOVE:   return "verliebt";
    case Mood::DIZZY:  return "schwindelig";
    case Mood::MAD:    return "sauer";
    case Mood::SLEEPY: return "muede";
    case Mood::SLEEP:  return "schlaeft";
  }
  return "?";
}

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline float ease(float v, float t, float k, float dt) { return v + (t - v) * (1.0f - expf(-k * dt)); }
static inline void mix3(float *c, const float *o, float a) {
  c[0] += (o[0] - c[0]) * a; c[1] += (o[1] - c[1]) * a; c[2] += (o[2] - c[2]) * a;
}
static void from565(uint16_t v, float *o) {
  o[0] = ((v >> 11) & 31) * (255.0f / 31); o[1] = ((v >> 5) & 63) * (255.0f / 63); o[2] = (v & 31) * (255.0f / 31);
}
// 4x4-Dithering: verhindert sichtbare Farbringe (das Display hat nur 65k Farben)
static const float BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static inline uint16_t to565(const float *c, int x, int y) {
  float d = BAYER[(y & 3) * 4 + (x & 3)] / 16.0f;
  int r = (int)(c[0] + d * 8), g = (int)(c[1] + d * 4), b = (int)(c[2] + d * 8);
  r = r > 255 ? 255 : (r < 0 ? 0 : r);
  g = g > 255 ? 255 : (g < 0 ? 0 : g);
  b = b > 255 ? 255 : (b < 0 ? 0 : b);
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// kleiner Zufallsgenerator (xorshift), damit eye.cpp ohne Arduino auskommt
static uint32_t s_rng = 0x5EED1234u;
static float rnd() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return (s_rng & 0xFFFFFF) / 16777216.0f; }
void eyeSeed(uint32_t s) { if (s) s_rng = s; }

// Herz als Abstandsfunktion (Spitze bei 0,0, nach oben ~1.1 hoch)
static float sdHeart(float x, float y) {
  x = fabsf(x);
  if (y + x > 1.0f) { float dx = x - .25f, dy = y - .75f; return sqrtf(dx * dx + dy * dy) - 0.35355339f; }
  float d1x = x, d1y = y - 1.0f;
  float m = .5f * fmaxf(x + y, 0.0f);
  float d2x = x - m, d2y = y - m;
  float dd = fminf(d1x * d1x + d1y * d1y, d2x * d2x + d2y * d2y);
  return sqrtf(dd) * ((x - y) > 0 ? 1.0f : -1.0f);
}
static float segDist(float px, float py, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
  float t = clamp01((wx * vx + wy * vy) / (vx * vx + vy * vy));
  float dx = wx - vx * t, dy = wy - vy * t;
  return sqrtf(dx * dx + dy * dy);
}

Eye::Eye(const EyeConfig &cfg) : c_(cfg) {
  nextBlink_ = c_.blinkEvery_s;
  prepare();
  buildSpans();
}

// Lage eines Pixels zur (leicht gekippten) Augen-Ellipse: < 1 = drin
float Eye::e2At(int x, int y) const {
  const Pre &p = p_;
  float side = x < 233 ? -1.f : 1.f;
  float px = x + .5f - side * (p.rx + 6), py = y + .5f;
  float dx = px - p.ox, dy = py - p.oy;
  float ex = (.9553365f * dx + side * .2955202f * dy) * p.irx;
  float ey = (.9553365f * dy - side * .2955202f * dx) * p.iry;
  return ex * ex + ey * ey;
}

// Einmal beim Start: pro Zeile ausrechnen, wo die Augen anfangen und aufhören.
// Danach muss shade() für die meisten Pixel gar nicht mehr rechnen.
void Eye::buildSpans() {
  for (int y = 0; y < 466; y++)
    for (int s = 0; s < 2; s++) {
      Span sp = {32767, -1, 32767, -1};
      for (int x = s ? 233 : 0; x < (s ? 466 : 233); x++) {
        float e2 = e2At(x, y);
        if (e2 < p_.eOut2) { if (x < sp.o0) sp.o0 = x; sp.o1 = x; }
        if (e2 <= p_.eIn2) { if (x < sp.i0) sp.i0 = x; sp.i1 = x; }
      }
      spans_[y][s] = sp;
    }
}

static inline uint32_t hmix(uint32_t h, float v, float q) {
  int32_t i = (int32_t)lrintf(v * q);
  return (h ^ (uint32_t)i) * 16777619u;
}
uint32_t Eye::visualKey() const {
  uint32_t h = 2166136261u;
  h = hmix(h, gx_, 128); h = hmix(h, gy_, 128);
  h = hmix(h, lid_, 512); h = hmix(h, low_, 512); h = hmix(h, heart_, 512);
  h = hmix(h, dz_, 512); h = hmix(h, mad_, 512); h = hmix(h, (float)st_, 1);
  if (dz_ > .05f) h = hmix(h, spin_, 128);
  if (heart_ > .02f) h = hmix(h, sinf(stT_ * 12), 128);
  for (auto &z : zs_) if (z.on) h = hmix(h, z.t, 128);
  return h;
}

void Eye::setMood(Mood m) { st_ = m; stT_ = 0; }
void Eye::poke() { idle_ = 0; if (st_ == Mood::SLEEP || st_ == Mood::SLEEPY) setMood(Mood::AWAKE); }
void Eye::tap() {
  Mood was = st_;
  poke();
  if (was == Mood::SLEEP) return;          // erst mal nur aufwachen
  setMood(Mood::LOVE); buzz_ = true;
}
void Eye::shake() {
  poke();
  if (st_ == Mood::DIZZY) { stT_ = 0; return; }  // weiter schwindelig
  setMood(Mood::DIZZY); buzz_ = true;
}
void Eye::forceSleepy() { idle_ = (float)c_.sleepAfter_s; setMood(Mood::SLEEPY); }
void Eye::setTilt(bool active, float x, float y) { tiltOn_ = active; tiltX_ = x; tiltY_ = y; }

float Eye::brightness() const { return dim_ * (c_.brightness / 255.0f); }

void Eye::update(float dt) {
  stT_ += dt; idle_ += dt;
  if (st_ == Mood::AWAKE && idle_ > c_.sleepAfter_s) setMood(Mood::SLEEPY);
  if (st_ == Mood::SLEEPY && stT_ > 8) setMood(Mood::SLEEP);
  if (st_ == Mood::LOVE && stT_ > 2.4f) setMood(Mood::AWAKE);
  if (st_ == Mood::DIZZY && stT_ > 2.8f) { setMood(Mood::MAD); madSide_ = rnd() < .5f ? -1.f : 1.f; }
  if (st_ == Mood::MAD && stT_ > 2.6f) setMood(Mood::AWAKE);

  // Blick
  bool awakeish = st_ == Mood::AWAKE || st_ == Mood::LOVE;
  if (tiltOn_ && st_ != Mood::SLEEP && st_ != Mood::MAD) { tx_ = tiltX_; ty_ = tiltY_; }
  else if (awakeish) {
    sacT_ -= dt;
    if (sacT_ <= 0) {
      sacT_ = 1 + rnd() * 2.2f;
      float a = rnd() * 2 * PI_F, r = rnd() < .35f ? 0 : .3f + rnd() * .6f;
      tx_ = cosf(a) * r; ty_ = sinf(a) * r * .8f;
    }
  } else if (st_ == Mood::MAD) { tx_ = madSide_ * .75f; ty_ = .1f; }   // schaut beleidigt weg
  else if (st_ == Mood::SLEEPY) { tx_ = 0; ty_ = .35f; }
  else { tx_ = 0; ty_ = 0; }
  float k = tiltOn_ ? 10 : 14;
  gx_ = ease(gx_, tx_, k, dt); gy_ = ease(gy_, ty_, k, dt);

  // Blinzeln
  blinkT_ += dt; float blink = 0;
  if (awakeish) {
    if (blinkT_ > nextBlink_) { blinkT_ = 0; nextBlink_ = c_.blinkEvery_s * (.6f + rnd() * .8f); }
    float b = blinkT_ / .16f; blink = b < 1 ? sinf(b * PI_F) : 0;
  }
  float lidT = st_ == Mood::SLEEPY ? .55f + .08f * sinf(stT_ * 1.6f)
             : st_ == Mood::SLEEP  ? 1.0f
             : st_ == Mood::DIZZY  ? .12f
             : st_ == Mood::MAD    ? .30f : 0.0f;
  lid_ = fmaxf(ease(lid_, lidT, st_ == Mood::SLEEP ? 2.2f : 9, dt), blink);
  low_ = ease(low_, st_ == Mood::LOVE ? .38f : 0, 10, dt);
  heart_ = ease(heart_, st_ == Mood::LOVE ? 1 : 0, 12, dt);
  dz_ = ease(dz_, st_ == Mood::DIZZY ? 1 : 0, 8, dt); spin_ += dt * (4 + 6 * dz_);
  mad_ = ease(mad_, st_ == Mood::MAD ? 1 : 0, 10, dt);
  dim_ = ease(dim_, st_ == Mood::SLEEP ? .25f : 1, 1.5f, dt);

  // Schlaf-Zs
  if (st_ == Mood::SLEEP && rnd() < dt * .9f)
    for (auto &z : zs_) if (!z.on) { z = {300, 140, 0, 16 + rnd() * 12, true}; break; }
  for (auto &z : zs_) if (z.on && (z.t += dt) >= 3.2f) z.on = false;
}

void Eye::prepare() {
  Pre &p = p_;
  p.ox = CX; p.oy = CX - 7; p.rx = (float)c_.eyeRadiusX; p.ry = (float)c_.eyeRadiusY; p.R = (float)c_.irisRadius;
  p.ix = p.ox + gx_ * c_.gazeRange; p.iy = p.oy + .09f*p.ry + gy_ * c_.gazeRange;
  p.pr = c_.pupilRadius * (st_ == Mood::SLEEPY ? 1.15f : 1.0f) * (1 - .2f * mad_);
  p.irx = 1.0f / p.rx; p.iry = 1.0f / p.ry;
  float m = 1.5f / fminf(p.rx, p.ry);
  p.eIn2 = (1 - m) * (1 - m); p.eOut2 = (1 + m) * (1 + m);

  // bei lid=0 liegt das Lid ganz über dem Auge (kein abgeschnittener Rand)
  float lidY = p.oy - p.ry - 22 * (1 - lid_) + lid_ * (p.ry * 2 + 40);
  p.lidY0 = lidY - 24 * lid_; p.lidYc = lidY + 40 * (1 - lid_) - 6;
  p.madDip = mad_ * 55;
  float ly = p.oy + p.ry - low_ * p.ry * 1.1f;
  p.lowOn = low_ > .01f; p.lowY0 = ly + 40; p.lowYc = ly - 60 * low_;

  p.heartOn = heart_ > .02f;
  float s = p.pr * (.7f + .5f * heart_) * (1 + .06f * sinf(stT_ * 12));
  p.hcx = p.ix; p.htipY = p.iy + p.pr * .1f + .9f * s; p.hk = 1.6f * s;
  p.heartA = clamp01(heart_ * 1.5f) * (1 - dz_);
  p.spiralOn = dz_ > .05f; p.spiralA = dz_; p.spin = spin_;
  p.pupilA = 1 - dz_;
  p.lineOn = lid_ > .92f; p.lineA = (lid_ - .92f) / .08f;

  from565(c_.colWhite, p.white); from565(c_.colIris, p.iris); from565(c_.colHeart, p.heartC);

  // Lidkanten hängen nur von der Spalte ab -> einmal pro Bild statt pro Pixel
  for (int x = 0; x < 466; x++) {
    float side = x < 233 ? -1.f : 1.f;
    float px = x + .5f - side * (p.rx + 6), dx = px - p.ox;
    float t = px * (1.0f / 466.0f), bez = 2 * t * (1 - t);
    float yl = p.lidY0 + bez * (p.lidYc - p.lidY0);
    if (p.madDip > 0) { float f = (.5f - .5f * side * dx / p.rx); if (f > 0) yl += p.madDip * f; }
    ylid_[x] = yl;
    ylow_[x] = p.lowY0 + bez * (p.lowYc - p.lowY0);
  }
  for (int i = 0; i < 16; i++) irisD_[i] = to565(p.iris, i & 3, i >> 2);
  zAny_ = false;
  for (auto &z : zs_) zAny_ |= z.on;
}

Rect Eye::contentRect() const {
  const Pre &p = p_;
  float extent = fmaxf(p.rx,p.ry) + 3;
  float width = p.rx + 6 + extent;
  Rect r = {(int16_t)(CX-width), (int16_t)(p.oy-extent), (int16_t)(CX+width), (int16_t)(p.oy+extent)};
  for (auto &z : zs_) if (z.on) {
    float sz = z.s + z.t * 8, zx = z.x + z.t * 22 + sinf(z.t * 3) * 8, zy = z.y - z.t * 30;
    int16_t a = (int16_t)(zx - 4), b = (int16_t)(zy - sz * .55f - 4), c = (int16_t)(zx + sz * .55f + 4), d = (int16_t)(zy + 4);
    if (a < r.x0) r.x0 = a;
    if (b < r.y0) r.y0 = b;
    if (c > r.x1) r.x1 = c;
    if (d > r.y1) r.y1 = d;
  }
  if (r.x0 < 0) r.x0 = 0;
  if (r.y0 < 0) r.y0 = 0;
  if (r.x1 > 465) r.x1 = 465;
  if (r.y1 > 465) r.y1 = 465;
  return r;
}

uint16_t Eye::shade(int x, int y) const {
  const Pre &p = p_;
  // Jede Displayhälfte hat ihr eigenes Auge. Die Pupillen schauen leicht nach innen.
  float side = x < 233 ? -1.f : 1.f;
  float px = x + .5f - side*(p.rx+6), py = y + .5f;
  float col[3] = {0, 0, 0};
  float dx = px - p.ox, dy = py - p.oy;
  const bool extras = p.lineOn || zAny_;   // Schlaf-Linie oder Zs: dann keine Abkürzungen
  const Span &sp = spans_[y][x >= 233];
  float eyeCov;
  if (x < sp.o0 || x > sp.o1) {
    if (!extras) return 0;                 // schnell: außerhalb der Augen ist alles schwarz
    eyeCov = 0;
  } else if (x >= sp.i0 && x <= sp.i1) eyeCov = 1;
  else {
    float ex = (.9553365f*dx + side*.2955202f*dy) * p.irx;
    float ey = (.9553365f*dy - side*.2955202f*dx) * p.iry;
    float e2 = ex*ex + ey*ey;
    float e = sqrtf(e2), gxx = ex * p.irx, gyy = ey * p.iry;
    float grad = sqrtf(gxx * gxx + gyy * gyy) / e;
    eyeCov = clamp01(.5f - (e - 1) / grad);
  }

  if (eyeCov > 0) {
    float idx = px - p.ix + side*.29f*p.rx, idy = py - p.iy;
    float d2 = idx*idx + idy*idy;
    float bound = p.heartOn ? 2*p.hk : fmaxf(p.R+7,p.pr+1);
    if (!extras) {
      float yl = ylid_[x];
      if (py <= yl - .5f) return 0;          // schnell: komplett unterm Oberlid
      if (eyeCov == 1 && d2 >= bound * bound && py >= yl + .5f && (!p.lowOn || py <= ylow_[x] - .5f))
        return irisD_[(y & 3) * 4 + (x & 3)];  // schnell: reine Irisfläche
    }
    for (int i=0; i<3; ++i) col[i] = p.iris[i];
    if (d2 < bound*bound) {
      float d = sqrtf(d2);
      // Spirale (schwindelig)
      if (p.spiralOn && d < .85f * p.R + 7) {
        float a = atan2f(idy, idx) - p.spin;
        a = fmodf(a, 2 * PI_F); if (a < 0) a += 2 * PI_F;
        float kr = .85f * p.R / (6 * PI_F), best = 1e9f;
        for (int n = 0; n < 3; n++) { float rn = kr * (a + 2 * PI_F * n); float dd = fabsf(d - rn); if (dd < best) best = dd; }
        mix3(col, p.white, clamp01(.5f - (best - 3.5f)) * p.spiralA);
      }
      // Pupille
      if (p.pupilA > 0 && heart_ < .999f) mix3(col, p.white, clamp01(p.pr * (1 - heart_) - d + .5f) * p.pupilA);
      // Herz
      if (p.heartOn) {
        float sd = sdHeart(idx / p.hk, (p.htipY - py) / p.hk) * p.hk;
        mix3(col, p.heartC, clamp01(.5f - sd) * p.heartA);
      }
    }
    // Oberlid (bei "sauer" mit Knick in der Mitte)
    float lc = clamp01(ylid_[x] - py + .5f);
    if (p.lowOn) lc = fmaxf(lc, clamp01(py - ylow_[x] + .5f));   // Unterlid (Lächeln)
    float keep = (1 - lc) * eyeCov;
    col[0] *= keep; col[1] *= keep; col[2] *= keep;
  }

  // --- geschlossenes Auge: geschwungene Linie ---
  if (p.lineOn) {
    float x0 = p.ox - .75f * p.rx, x1 = p.ox + .75f * p.rx, w = x1 - x0;
    float tt = (px - x0) / w, dist;
    if (tt >= 0 && tt <= 1) {
      float yc = p.oy + 12 + 2 * tt * (1 - tt) * 48;
      float slope = 2 * (1 - 2 * tt) * 48 / w;
      dist = fabsf(py - yc) / sqrtf(1 + slope * slope);
    } else {
      float ex2 = tt < 0 ? x0 : x1, ey2 = p.oy + 12;
      dist = sqrtf((px - ex2) * (px - ex2) + (py - ey2) * (py - ey2));
    }
    mix3(col, p.iris, clamp01(5.5f - dist) * p.lineA);
  }

  px = x + .5f;
  // --- Zs beim Schlafen ---
  for (auto &z : zs_) if (z.on) {
    float sz = z.s + z.t * 8, zx = z.x + z.t * 22 + sinf(z.t * 3) * 8, zy = z.y - z.t * 30;
    float h = sz * .55f, wv = sz * .13f;
    if (px < zx - wv || px > zx + h + wv || py < zy - h - wv || py > zy + wv) continue;
    float dd = fminf(segDist(px, py, zx, zy - h, zx + h, zy - h),
               fminf(segDist(px, py, zx + h, zy - h, zx, zy), segDist(px, py, zx, zy, zx + h, zy)));
    float a = fmaxf(0, 1 - z.t / 3.2f) * .8f;
    mix3(col, p.iris, clamp01(wv * .5f - dd + .5f) * a);
  }
  return to565(col, x, y);
}
