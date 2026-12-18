// eye.cpp – Zustände und Zeichnen des Auges
// Gleiche Logik wie der Browser-Simulator (sim/index.html), nur in C++.
// Jeder Pixel wird einzeln berechnet (mit weichen Kanten), so braucht es
// keinen Bildspeicher und kann direkt in Streifen ans Display gehen.
#include "eye.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
// große Masken ins PSRAM (8 MB), nicht in den knappen internen Speicher
static uint8_t *bigAlloc(size_t n) { return (uint8_t *)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
#else
static uint8_t *bigAlloc(size_t n) { return (uint8_t *)malloc(n); }
#endif

static const float PI_F = 3.14159265f;
static const float CX = 233.0f;   // Mitte des 466er Displays

const char *moodName(Mood m) {
  switch (m) {
    case Mood::AWAKE:  return "wach";
    case Mood::LOVE:   return "verliebt";
    case Mood::SHAKE: return "aufgeschreckt";
    case Mood::DIZZY:  return "schwindelig";
    case Mood::MAD:    return "sauer";
    case Mood::SLEEPY: return "muede";
    case Mood::SLEEP:  return "schlaeft";
  }
  return "?";
}

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline float ease(float v, float t, float k, float dt) { return v + (t - v) * (1.0f - expf(-k * dt)); }
// wie ease, rastet aber ein, wenn das Ziel fast erreicht ist -> Bild steht danach wirklich still
static inline float easeSnap(float v, float t, float k, float dt, float eps = .0015f) {
  v = ease(v, t, k, dt);
  return fabsf(v - t) < eps ? t : v;
}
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
static inline float segDist2(float px, float py, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
  float t = clamp01((wx * vx + wy * vy) / (vx * vx + vy * vy));
  float dx = wx - vx * t, dy = wy - vy * t;
  return dx * dx + dy * dy;
}

Eye::Eye(const EyeConfig &cfg) : c_(cfg) {
  prepare();
}

// Schnittpunkte der gedrehten Ellipsen mit einer Bildzeile.
// Beide Augen teilen sich die Wurzeln, die Neigung ist gespiegelt.
void Eye::buildSpans() {
  const Pre &p = p_;
  const float c = .9553365f, s = .2955202f;
  float u = p.irx*p.irx, v = p.iry*p.iry;
  float inv = 1/(c*c*u + s*s*v), skew = c*s*(u-v)*inv;
  float factor = u*v*inv;
  for (int y=0; y<466; ++y) {
    float dy = y+.5f-p.oy, h = dy*dy*factor;
    if (h >= p.eOut2) {
      spans_[y][0] = spans_[y][1] = {32767,-1,32767,-1};
      continue;
    }
    float outer = sqrtf((p.eOut2-h)*inv);
    float inner = sqrtf(fmaxf(0,p.eIn2-h)*inv);
    float offset = p.rx+6-skew*dy;
    for (int e=0; e<2; ++e) {
      float mid = p.ox-.5f+(e ? offset : -offset);
      // Konservativ runden. An der Kante berechnet renderRow die Deckkraft.
      spans_[y][e] = {(int16_t)(mid-outer), (int16_t)(mid+outer+1),
                      (int16_t)(mid-inner+1), (int16_t)(mid+inner)};
    }
  }
}

static inline uint32_t hmix(uint32_t h, float v, float q) {
  int32_t i = (int32_t)lrintf(v * q);
  return (h ^ (uint32_t)i) * 16777619u;
}
uint32_t Eye::visualKey() const {
  uint32_t h = outlineKey();
  h = hmix(h, scale_, 8192); h = hmix(h, pupil_, 8192);
  h = hmix(h, gx_, 8192); h = hmix(h, gy_, 8192);
  h = hmix(h, lid_, 8192); h = hmix(h, low_, 8192); h = hmix(h, heart_, 8192);
  h = hmix(h, dz_, 8192); h = hmix(h, mad_, 8192); h = hmix(h, (float)st_, 1);
  if (dz_ > .05f) h = hmix(h, fmodf(spin_, 2 * PI_F), 8192);
  if (heart_ > .02f) h = hmix(h, sinf(stT_ * 12), 8192);
  for (auto &z : zs_) if (z.on) h = hmix(h, z.t, 8192);
  return h;
}

void Eye::setMood(Mood m) {
  if(noSleep && (m==Mood::SLEEPY||m==Mood::SLEEP))return;
  hideTime_=0;peek_=0;st_ = m; stT_ = 0;custom_=false;winkTime_=0;
  if(m==Mood::SLEEP)grump_=0;
  dream_=rest::Dream{};dreamT_=5;
  if(m==Mood::SLEEPY){
    bool fight=sleepStyle_!=4&&personality.energy>.5f&&!clock.night()&&rnd()<.42f;
    sleepStyle_=fight?4:(sleepStyle_+1+unsigned(rnd()*6))%7;
  }
  if(m==Mood::SLEEP){nextDream_=50+20*rnd();nextZ_=.7f;}
  motion_ = Motion::Count; nextAct_ = 6;
  waking_ = looking_ = secondLook_ = false;
  glanceIn_ = 1.5f;
  restX_ = restY_ = 0;
  if (m != Mood::SLEEP) for (auto &z : zs_) z.on = false;
}
void Eye::returnHome(uint32_t seconds){
  personality.curiosity=1;
  bool shy=memory.bond<.18f;
  bool sulk=seconds>1800&&memory.bond>.5f&&personality.irritation>.22f;
  if(sulk)react(Motion::Sulky);
  else if(seconds>=3600&&memory.bond>.6f)tap();
  else if(seconds>=600)react(shy?Motion::Shy:Motion::Excited);
  else if(seconds<10)react(Motion::Peekaboo);
  else react(shy?Motion::Inspect:memory.likes(2)?Motion::Orbit:Motion::Hello);
}
void Eye::contact(){
  if(hiding())react(Motion::Peekaboo);
  bool elapsed=memory.record(clock);
  if(elapsed||away_>=10800)reunion_=true;
  // Untouched for a while but still awake: he was lost in his own world
  // and does a double take when you reach for him.
  if(st_==Mood::AWAKE&&quiet_>=70&&!reunion_&&!hiding())notice_=8;
  away_=quiet_=0;asked_=false;
}
void Eye::stir(){
  if(st_==Mood::SLEEP&&!dreaming()&&peekCool_<=0&&depth()<.9f){
    peek_=1.45f;peekCool_=14;
  }
}
void Eye::poke() {
  idle_ = 0;
  if (st_ == Mood::SLEEP || st_ == Mood::SLEEPY) {
    bool asleep=st_==Mood::SLEEP;
    bool stubborn=asleep&&wakeDebt_>0;
    bool morning=asleep&&clock.valid()&&clock.hour>=6&&clock.hour<11;
    setMood(Mood::AWAKE);
    if(asleep){
      grump_=(clock.night()||wakeDebt_>0)?2.4f:0;
      wakeDebt_=110;
      if(grump_)personality.irritation=clamp01(personality.irritation+.18f);
    }
    if(stubborn){react(Motion::Peekaboo);mirror_=-1;tempo_=.76f;}
    else if(morning)react(Motion::Stretch);
    waking_ = true;
  }
}
// Count travel, not time spent pressing the display. Keep a little warmth
// between separate strokes, and let an uninterrupted cuddle settle in.
void Eye::stroke(float pixels) {
  if(pixels<2)return;
  poke();
  if(st_!=Mood::AWAKE)setMood(Mood::AWAKE);
  if(sulkT_>0||sulkPending_){sulkT_=0;sulkPending_=false;makeUp_=true;personality.irritation*=.4f;}
  cancelMotion();
  float amount=fminf(32,pixels)/1560.f;
  petTarget_=clamp01(petTarget_+amount*(.91f+.40f*personality.trust));
  personality.trust=clamp01(personality.trust+.14f*amount);
  personality.irritation=clamp01(personality.irritation-.8f*amount);
  petGrace_=.48f;protect_=1.25f;
}
void Eye::visit(bool present){
  if(present&&!near_&&(settled()||hiding())){
    personality.curiosity=1;
    react(memory.bond>.45f?Motion::Hello:Motion::Inspect);
  }
  near_=present;
}
void Eye::circle(int direction){
  contact();memory.count(memory.gestures,3,2);memory.experience=3;memory.cuddle(0,.5f);petTarget_=petGrace_=0;react(Motion::Orbit);mirror_=direction;tempo_=1;
}
void Eye::pokeSide(int side){
  contact();respond(Cue::Poke);
  winkSide_=side;winkTime_=side?.44f:0;mirror_=side>0?-1:1;
}
void Eye::petEnd(float side,float speed){
  contact();
  if(speed>850){petTarget_=petGrace_=0;react(Motion::Tickle);return;}
  int sideNow=side<-.12f?-1:side>.12f?1:0;
  repeats_=sideNow&&lastPet_==sideNow?repeats_+1:1;
  lastPet_=sideNow;memory.experience=1;
  int level=int(memory.bond*4);
  bool forgive=personality.irritation>.22f;
  bool favorite=memory.side*side>.036f;
  unsigned style=speed<325?0:1;
  memory.count(memory.gestures,3,style);
  bool loved=memory.likes(style);
  memory.cuddle(side,loved?1.3f:style==0?1:.65f);
  if(loved){personality.irritation*=.42f;petGrace_+=.65f;}
  finishPet();
  if(int(memory.bond*4)>level){tap();return;}
  if(loved&&memory.bond>.4f){react(style==0?Motion::Nestle:Motion::Tickle);return;}
  if(memory.bond>=.75f&&favorite&&speed<325){
    petGrace_=2.4f;react(Motion::Purr);return;
  }
  if(repeats_>=3){repeats_=0;winkSide_=-sideNow;
    react(Motion::Suspicious);mirror_=sideNow;winkTime_=.54f;return;}
  if(forgive||favorite||speed<325){
    personality.irritation=clamp01(personality.irritation-.28f);
    petGrace_+=favorite?.7f:.32f;
    if(petTarget_<.3f)react(forgive?Motion::Soothe:favorite?Motion::Purr:Motion::Nestle);
  }
}
void Eye::finishPet() {
  if(petTarget_<.3f) { respond(Cue::Pet);return; }
  personality.choose(Cue::Pet,rnd());
  petGrace_=.32f+1.12f*petTarget_;
  protect_=petGrace_+.65f;
  glanceIn_=protect_+1;
  looking_=secondLook_=false;
  cancelMotion();
}
void Eye::unplug(){
  personality.charging=false;
  respond(Cue::Unplug);
}
void Eye::power(bool charging,bool low) {
  bool connected=charging&&!personality.charging;
  bool drained=low&&!charging&&(!personality.low||personality.charging);
  personality.charging=charging;personality.low=low;
  if(connected&&(pleaded_||hunger_>=0)&&st_!=Mood::SLEEP){
    // He asked for it: a relieved "ahh" or eager little sips.
    memory.experience=4;pleaded_=false;hunger_=-1;
    static const Motion relief[]={Motion::Relief,Motion::Slurp};
    react(pickAnnoyed(relief,2));buzz_=true;protect_=1.2f;
  }
  else if(connected){memory.experience=4;pleaded_=false;hunger_=-1;respond(Cue::Charge);}
  else if(drained)respond(Cue::Low);
}
void Eye::battery(int percent){
  // Below 30 % on battery he starts asking for the charger.
  if(percent>=0&&percent<=30&&!personality.charging){
    if(hunger_<0)nextPlead_=6+4*rnd();
    hunger_=percent;
  }else{
    hunger_=-1;
    if(percent>35)pleaded_=false;
  }
}
void Eye::respond(Cue cue) {
  if(cue==Cue::Count)return;
  if(cue==Cue::Poke||cue==Cue::Double){petTarget_=0;petGrace_=0;}
  bool sensor=cue==Cue::Gentle||cue==Cue::Lift||cue==Cue::Flip||cue==Cue::Land;
  if(sensor&&cue!=Cue::Flip&&(protect_>0||st_==Mood::SHAKE||st_==Mood::LOVE))return;
  const bool tapped=cue==Cue::Poke||cue==Cue::Double;
  if(tapped){
    taps_+=cue==Cue::Double?1.6f:1;
    // Silent treatment: taps only earn a "hmph" and a longer sulk.
    if(sulkT_>0&&st_==Mood::AWAKE){
      sulkT_=fminf(22,sulkT_+2.5f);
      personality.irritation=clamp01(personality.irritation+.04f);
      static const Motion hmph[]={Motion::Hmph,Motion::HmphNose,Motion::HmphShake};
      react(pickAnnoyed(hmph,3));protect_=.5f;return;
    }
  }
  if(cue==Cue::Hold&&sulkT_>0){sulkT_=0;makeUp_=false;personality.irritation*=.4f;makeUp();protect_=1.2f;return;}
  if(cue==Cue::Pet&&makeUp_){makeUp_=false;personality.choose(cue,rnd());makeUp();protect_=1.2f;return;}
  Motion choice=personality.choose(cue,rnd());
  if(cue==Cue::Double&&personality.irritation<.25f)choice=Motion::Knock;
  if(tapped&&st_!=Mood::LOVE){
    float irr=personality.irritation;
    if((irr>.8f||taps_>6.5f)&&st_!=Mood::MAD){
      // Fed up: angry brows and a shaky fume, then the silent treatment.
      setMood(Mood::MAD);madSide_=rnd()<.5f?-1.f:1.f;fume_=true;
      fumeStyle_=(fumeStyle_+1+unsigned(rnd()*2))%3;
      buzz_=true;sulkPending_=true;taps_=0;personality.irritation=fmaxf(irr,.85f);
      protect_=1.5f;return;
    }
    if(st_==Mood::MAD)return;   // already fuming
    if(irr>.5f){
      static const Motion annoyed[]={Motion::Huff,Motion::HeadShake,Motion::Pout,Motion::Roll,Motion::Glare,
        Motion::Tsk,Motion::Grumble,Motion::LookAway};
      choice=pickAnnoyed(annoyed,8);
    }else if(irr>.22f||taps_>2.6f){
      static const Motion irked[]={Motion::Squint,Motion::Flinch,Motion::SideEye,Motion::Dodge,
        Motion::Stare,Motion::Recoil};
      choice=pickAnnoyed(irked,6);
    }
  }
  if(cue==Cue::Lift&&rnd()<.5f)choice=Motion::Surprise;
  bool touch=cue==Cue::Poke||cue==Cue::Pet||cue==Cue::Hold||cue==Cue::Double||cue==Cue::Lift;
  if(touch&&motion_==Motion::Notice&&st_==Mood::AWAKE)return;   // let the double take finish
  if(touch&&notice_>0){choice=Motion::Notice;notice_=0;}
  if(choice!=Motion::Notice&&(cue==Cue::Pet||cue==Cue::Poke)&&personality.trust>.65f&&
      personality.irritation<.1f&&rnd()<.17f&&st_!=Mood::LOVE){tap();protect_=1;return;}
  react(choice);
  protect_=sensor?.8f:1.2f;
}
void Eye::makeUp(){
  static const Motion kinds[]={Motion::MakeUp,Motion::MakeUpShy,Motion::MakeUpSigh};
  react(pickAnnoyed(kinds,3));
}
void Eye::sulk(){
  static const Motion kinds[]={Motion::Ignore,Motion::IgnoreCasual,Motion::IgnoreSlump};
  react(pickAnnoyed(kinds,3));
}
Motion Eye::pickAnnoyed(const Motion *list,unsigned n){
  unsigned start=unsigned(rnd()*n)%n;
  for(unsigned j=0;j<n;++j){
    Motion m=list[(start+j)%n];
    if(m!=annoyLast_[0]&&m!=annoyLast_[1]){annoyLast_[1]=annoyLast_[0];return annoyLast_[0]=m;}
  }
  return list[start];
}
void Eye::react(Motion motion) {
  idle_ = 0;
  setMood(Mood::AWAKE);
  startPose_={gx_,gy_,scale_,lid_,low_};
  tempo_=.81f+.25f*personality.energy+.095f*rnd();
  mirror_=rnd()<.5f?-1:1;
  motion_ = motion; elapsed_ = 0; idlePlay_ = false;
  vary();
}
void Eye::vary(){
  // The same clip never plays twice exactly alike.
  ampX_=.86f+.26f*rnd();ampY_=.86f+.26f*rnd();
}
void Eye::tap() {
  Mood was = st_;
  poke();
  if (was == Mood::SLEEP) return;          // erst mal nur aufwachen
  setMood(Mood::LOVE); buzz_ = true;
}
void Eye::shake(float strength) {
  poke();
  if (st_ == Mood::SHAKE) return; // Sensor-Nachschwingen startet den Clip nicht neu.
  contact();memory.experience=2;
  personality.irritation=clamp01(personality.irritation+.17f+.13f*clamp01(strength));
  personality.energy=clamp01(personality.energy-.07f);
  shakeIndex_ = (shakeIndex_ + (rnd()<.5f ? 1 : 2)) % 3;
  pace_ = .93f+.14f*rnd();
  bias_ = 2*PI_F*rnd();
  direction_ = rnd()<.5f ? -1 : 1;
  phase_ = duration_ = hold_ = 0;
  impact_ = clamp01(strength);
  power_ = .68f*impact_;
  setMood(Mood::SHAKE);
  buzz_ = true;
}

void Eye::driveShake(float strength) {
  // Motorimpuls beim Start nicht als zusätzliche Bewegung zählen.
  if (st_!=Mood::SHAKE || stT_<.14f) return;
  hold_=.28f;
  impact_=fmaxf(impact_,clamp01(strength));
  idle_=0;
}

void Eye::dizzy() {
  poke();
  if (st_ == Mood::DIZZY) { stT_ = 0; return; }  // weiter schwindelig
  setMood(Mood::DIZZY); buzz_ = true;
}
void Eye::dreamNow() {
  if(st_!=Mood::SLEEP || dreaming())return;
  unsigned prior=dreamStyle_;
  dreamStyle_=(dreamStyle_+1+unsigned(rnd()*8))%9;
  if(memory.experience&&rnd()<.75f){
    unsigned preferred=memory.experience==1?0:memory.experience==3?6:memory.experience==4?7:2;
    if(preferred!=prior)dreamStyle_=preferred;
  }
  dreamSide_=rnd()<.5f?-1.f:1.f;
  dreamT_=0;nextDream_=50+20*rnd();
  for(auto &z:zs_)z.on=false;
  nextZ_=5.2f;
}
void Eye::forceSleepy() { idle_ = (float)c_.sleepAfter_s; setMood(Mood::SLEEPY); }
void Eye::setTilt(bool active, float x, float y) { tiltOn_ = active; tiltX_ = x; tiltY_ = y; }

float Eye::brightness() const { return dim_ * (c_.brightness / 255.0f); }

void Eye::update(float dt) {
  if (st_==Mood::SHAKE && hold_>0) {
    // Die Hüllkurve halten, die Phase der Bewegung läuft lückenlos weiter.
    hold_=fmaxf(0,hold_-dt);
    duration_=fminf(2.8f,duration_+dt);
    impact_*=expf(-dt*1.6f);
    if (stT_>.7f) stT_=ease(stT_,.7f,3,dt);
    else stT_=fminf(.7f,stT_+dt);
  } else stT_+=dt;
  personality.tick(dt,st_==Mood::SLEEP);
  personality.trust=fmaxf(personality.trust,.35f+.48f*memory.bond);
  away_=fminf(10801,away_+dt);
  peek_=fmaxf(0,peek_-dt);peekCool_=fmaxf(0,peekCool_-dt);
  if(reunion_&&st_==Mood::AWAKE&&petLevel_==0&&!tiltOn_){
    reunion_=false;react(memory.bond>.5f?Motion::Nuzzle:Motion::Excited);
  }
  if(clock.valid()&&clock.hour==0&&clock.minute==0&&memory.midnight!=unsigned(clock.date())){
    memory.midnight=clock.date();
    if(st_==Mood::SLEEP){dreamNow();dreamStyle_=5;}
    else if(settled())react(Motion::Midnight);
  }
  quiet_=fminf(900,quiet_+dt);
  wakeDebt_=fmaxf(0,wakeDebt_-dt);
  grump_=fmaxf(0,grump_-dt);
  if(st_==Mood::AWAKE)rare_-=dt;
  winkTime_=fmaxf(0,winkTime_-dt);
  wink_=easeSnap(wink_,winkTime_>.19f?1:0, winkTime_>.19f?21:10,dt);
  shiftTime_+=dt;
  if(shiftTime_>=47){shiftTime_-=47;shift_=(shift_+1)%8;}
  protect_=fmaxf(0,protect_-dt);
  petGrace_=fmaxf(0,petGrace_-dt);
  if(st_!=Mood::AWAKE){petGrace_=0;petTarget_=0;}
  if(!petGrace_)petTarget_=fmaxf(0,petTarget_-.65f*dt);
  petLevel_=easeSnap(petLevel_,petTarget_,5,dt);
  float weight=st_==Mood::AWAKE&&tiltOn_?rest::curve(petLevel_/.36f):0;
  leanX_=easeSnap(leanX_,weight*tiltX_*23,9,dt,.04f);
  leanY_=easeSnap(leanY_,weight*tiltY_*30,9,dt,.04f);
  float q=clamp01((petLevel_-.12f)/.8f);
  close_=q*q*(3-2*q);
  if(petLevel_>0)petPhase_+=dt*(4.4f+1.8f*petLevel_);
  else petPhase_=0;
  bob_=close_*(2.7f*sinf(petPhase_)+.6f*sinf(3*petPhase_));
  // Refresh from valid inverted samples. Losing the sensor also releases the pose.
  hangSignal_=fmaxf(0,hangSignal_-dt);
  if(hangSignal_>0){
    idle_=0;
    hangTime_=fminf(10,hangTime_+dt);
    woozy_=rest::curve((hangTime_-1.8f)/6.f);
  }else{
    hangTime_=0;
    woozy_=fmaxf(0,woozy_-dt*.32f);
    idle_+=dt;
  }
  if(hiding()&&!personality.low){idle_=0;hideTime_=fmodf(hideTime_+dt,7.9534f);}
  else hideTime_=0;
  if (!noSleep && st_ == Mood::AWAKE && idle_ > c_.sleepAfter_s) setMood(Mood::SLEEPY);
  if (st_ == Mood::SLEEPY && stT_ >= 8) setMood(Mood::SLEEP);
  if (st_ == Mood::LOVE && stT_ > 2.4f) setMood(Mood::AWAKE);
  if (st_ == Mood::DIZZY && stT_ > 2.8f) { setMood(Mood::MAD); madSide_ = rnd() < .5f ? -1.f : 1.f; }
  Pose pose;
  if (st_ == Mood::SHAKE && !animation::shakePose(shakeIndex_,stT_,pose))
    setMood(Mood::AWAKE);
  const bool burst = st_ == Mood::SHAKE;
  if (st_ == Mood::MAD && stT_ > 2.6f) {
    setMood(Mood::AWAKE);fume_=false;
    if(sulkPending_){sulkPending_=false;sulkT_=12+6*rnd();sulk();}
  }
  taps_=fmaxf(0,taps_-dt*.55f);
  if(sulkT_>0&&st_==Mood::AWAKE){
    idle_=0;notice_=0;
    sulkT_-=dt;
    // Cooled off on his own; don't start another turn-away just before that.
    if(sulkT_<=0||(motion_==Motion::Count&&sulkT_<3)){
      sulkT_=0;
      static const Motion cool[]={Motion::Sigh,Motion::CoolOff,Motion::Peek};
      react(pickAnnoyed(cool,3));
    }else if(motion_==Motion::Count)sulk();                  // keep sulking
  }else if(st_!=Mood::AWAKE&&st_!=Mood::MAD&&!sulkPending_)sulkT_=0;
  if(makeUp_&&st_==Mood::AWAKE&&petTarget_<.05f&&petGrace_<=0&&petLevel_<.05f&&motion_==Motion::Count){makeUp_=false;makeUp();}

  // Leerlauf unterbricht weder Eingaben noch das Einschlafen.
  // Boredom builds while nobody touches him; it fades the moment you do.
  // It ramps up faster with a short sleep timer, so he still gets restless before dozing off.
  float ramp=noSleep?150.f:fmaxf(50.f,fminf(150.f,c_.sleepAfter_s-50.f));
  bored_=clamp01((quiet_-40)/ramp)*(clock.night()?.4f:1.f);
  if(notice_>0){
    notice_=fmaxf(0,notice_-dt);
    // Not answered by a tap: once petting or the touch reaction is over.
    if(notice_>0&&notice_<7.2f&&st_==Mood::AWAKE&&petLevel_<.05f&&!tiltOn_&&
       (motion_==Motion::Count||idlePlay_)){notice_=0;react(Motion::Notice);}
  }
  if(hunger_>=0&&!personality.charging&&st_==Mood::AWAKE&&sulkT_<=0){
    if((nextPlead_-=dt)<=0&&motion_==Motion::Count&&!tiltOn_&&petLevel_<.05f){
      static const Motion ask[]={Motion::Plead,Motion::Yawn,Motion::LookForCable};
      static const Motion weak[]={Motion::Wilt,Motion::Plead,Motion::Yawn,Motion::LookForCable};
      react(hunger_<=15?pickAnnoyed(weak,4):pickAnnoyed(ask,3));
      pleaded_=true;
      // More often the emptier he gets: about every 2.5 min at 30 %, 45 s near empty.
      nextPlead_=40+95*clamp01((hunger_-10)/20.f)+20*rnd();
    }
  }
  if (st_ == Mood::AWAKE && !tiltOn_ && motion_ == Motion::Count && (nextAct_ -= dt) <= 0) {
    custom_=false;
    Motion holiday=clock.holiday();
    // Pick the tempo first so a scene is only chosen if it can finish,
    // at that tempo, before he falls asleep.
    const float tempo=.75f+.34f*personality.energy+.1f*rnd()+.15f*bored_;
    auto fits=[&](Motion m){return noSleep||motionSeconds(m)/tempo+2<c_.sleepAfter_s-idle_;};
    auto pickFrom=[&](const Motion *list,unsigned n,Motion *last){
      unsigned start=unsigned(rnd()*n)%n;
      for(int strict=1;strict>=0;--strict)
        for(unsigned j=0;j<n;++j){
          Motion m=list[(start+j)%n];
          if(strict&&(m==last[0]||m==last[1]))continue;
          if(!fits(m))continue;
          last[1]=last[0];last[0]=m;return m;
        }
      return Motion::Count;
    };
    Motion chosen=Motion::Count;
    if(asked_&&near_&&quiet_>65&&memory.bond>.55f&&!clock.night()&&rnd()<.38f){
      motion_=Motion::Sulky;quiet_=0;
    }else if(holiday!=Motion::Count&&memory.lastEvent!=unsigned(clock.date())&&!clock.night()){
      motion_=holiday;memory.lastEvent=clock.date();
    }else if(!asked_&&!clock.night()&&!personality.low&&quiet_>=fminf(95,c_.sleepAfter_s*.66f)&&idle_+3<c_.sleepAfter_s){
      motion_=memory.bond>.48f?Motion::Nuzzle:Motion::Yoohoo;asked_=true;
    }else if(rare_<=0&&!clock.night()){
      motion_=rnd()<.5f?Motion::Hiccup:Motion::Sneeze;rare_=90+210*rnd();
    }else if(bored_>.3f&&rnd()<.6f*bored_&&[&]{
      // Bored: sillier, restless, trying to get your attention.
      static const Motion silly[]={Motion::Sigh,Motion::LookForYou,Motion::Knock,Motion::Fidget,
        Motion::Metronome,Motion::Roll,Motion::Peekaboo,Motion::Skip};
      return (chosen=pickFrom(silly,sizeof(silly)/sizeof(silly[0]),boredLast_))!=Motion::Count;}()){
      motion_=chosen;
    }else if(pack.count&&rnd()<.24f){custom_=true;motion_=Motion::Track;}
    else if(personality.charging&&rnd()<.4f)motion_=personality.energy>.72f?Motion::Spark:Motion::Recharge;
    else if(clock.night()&&rnd()<.5f)motion_=Motion::Doze;
    else if(clock.valid()&&memory.hours[clock.hour]>=4&&rnd()<.35f)motion_=Motion::Listen;
    else if(rnd()<.5f&&[&]{
      // Long scenes (10-30 s): nobody watches around the clock, so give
      // the idle time real stretches of life. Never repeat the last two.
      static const Motion longs[]={Motion::Stargaze,Motion::Wanderlust,Motion::DeepThought,Motion::SleepyBlinks,
        Motion::Patrol,Motion::Metronome,Motion::WatchBird,Motion::Hum,Motion::LazyRoll,Motion::Fidget,
        Motion::Dreamy,Motion::SpiderWatch,Motion::Zen,Motion::Lighthouse};
      static const Motion calm[]={Motion::Zen,Motion::SleepyBlinks,Motion::Dreamy};
      if(personality.energy<.28f&&rnd()<.3f)chosen=pickFrom(calm,3,longLast_);
      if(chosen==Motion::Count)chosen=pickFrom(longs,sizeof(longs)/sizeof(longs[0]),longLast_);
      return chosen!=Motion::Count;}()){
      motion_=chosen;
    }else if(rnd()<.42f){
      static const Motion plays[]={Motion::Hide,Motion::Daydream,Motion::Surprise,Motion::Stretch,
        Motion::Thinking,Motion::Suspicious,Motion::MeltAway,Motion::Peekaboo};
      motion_=plays[unsigned(rnd()*8)];
    }else if(memory.bond<.12f&&rnd()<.28f)motion_=Motion::Shy;
    else motion_ = personality.choose(Cue::Idle,rnd());
    tempo_=tempo;
    mirror_=rnd()<.5f?-1:1;
    startPose_={gx_,gy_,scale_,lid_,low_};
    elapsed_ = 0; idlePlay_ = true;
    vary();
  }
  if (motion_ != Motion::Count) elapsed_ += dt*tempo_;
  if(hiding())elapsed_=fminf(.82f,elapsed_);
  bool active = burst || (custom_?pack.sample(elapsed_,pose):sampleMotion(motion_, elapsed_, pose));
  if(active&&!burst) {
    pose.x*=mirror_;
    if(!custom_){pose.x=fmaxf(-1,fminf(1,pose.x*ampX_));pose.y=fmaxf(-1,fminf(1,pose.y*ampY_));}
    float u=clamp01(elapsed_/.135f);u=u*u*(3-2*u);
    auto mix=[u](float a,float b){return a+(b-a)*u;};
    pose={mix(startPose_.x,pose.x),mix(startPose_.y,pose.y),mix(startPose_.scale,pose.scale),
          mix(startPose_.upper,pose.upper),mix(startPose_.lower,pose.lower)};
  }
  float t=elapsed_;
  auto pulse=[t](float a,float b,float c,float d){return rest::curve((t-a)/(b-a))*rest::curve((d-t)/(d-c));};
  float effect=0,drop=0,size=1;orbitY_=0;
  if(active&&!custom_){
    switch(motion_){
      case Motion::Hide:{
        float peek=rest::curve((sinf(hideTime_*.79f-2)-.76f)/.24f);
        drop=(284-57*peek)*rest::curve(t/.76f);pose.y-=1.55f*peek;break;
      }
      case Motion::MeltAway:drop=132*pulse(.4f,1.9f,2.12f,2.71f);size=1-drop*.0026f;break;
      case Motion::Surprise:size=1-.76f*pulse(0,.135f,.19f,.42f);break;
      case Motion::Stretch:winkSide_=t<1?-1:1;wink_=fmaxf(wink_,.65f*(pulse(0,.33f,.54f,.97f)+pulse(1,1.3f,1.45f,1.93f)));break;
      case Motion::Daydream:effect=39*pulse(.15f,1.28f,1.68f,1.96f);break;
      case Motion::Thinking:{float a=pulse(0,.34f,1.89f,2.22f);effect=21*a*cosf(t*8);pose.y=0;orbitY_=20*a*sinf(t*8);break;}
      case Motion::Peekaboo:winkSide_=mirror_>0?1:-1;wink_=fmaxf(wink_,pulse(0,.28f,1.42f,1.78f));break;
      default:break;
    }
  }
  apart_=easeSnap(apart_,effect,32,dt);
  if(st_==Mood::AWAKE&&motion_==Motion::Peekaboo&&grump_>0){
    pose.x=-.83f;pose.upper+=.34f*pulse(.2f,.45f,.85f,1.22f);
  }
  if(st_==Mood::SLEEPY){pose=rest::settle(sleepStyle_,stT_);active=true;}
  if(st_==Mood::AWAKE&&petLevel_>0) {
    pose.lower=fmaxf(pose.lower,.38f*petLevel_);
    pose.scale+=.11f*petLevel_;
  }
  if (!active && motion_ != Motion::Count) {
    motion_ = Motion::Count;custom_=false;
    nextAct_ = (3.5f+4*(1-personality.curiosity)+rnd()*4)*(1-.45f*bored_);
    looking_ = secondLook_ = false;
    glanceIn_ = 1.6f;
  }
  // Life layer: like a little star floating in space, the eyes are never
  // still. Everything here is slow, continuous and layered from sines that
  // never line up, so nothing jumps and no loop is visible. It fades in and
  // out instead of switching, so petting, shaking and tilting stay clean.
  const bool alive=st_==Mood::AWAKE&&!burst&&woozy_==0&&!tiltOn_&&close_<.3f&&!waking_;
  life_=easeSnap(life_,alive?1.f:0.f,alive?.9f:6,dt);
  lifeT_=fmodf(lifeT_+dt*(.7f+.6f*personality.energy),6283.2f);
  breath_=fmodf(breath_+dt*2*PI_F/(4.2f+1.6f*(1-personality.energy)),2*PI_F);
  // Breathing: a soft swell, slightly longer on the way out.
  float inhale=sinf(breath_)+.22f*sinf(2*breath_-.6f);
  scale_ = easeSnap(scale_, pose.scale*(1+.017f*life_*inhale), 32, dt);
  // Pupils: slowly wider when curious or happy, narrower when sulky or bored.
  {
    float want=1+.09f*clamp01((personality.curiosity-.5f)*2)
               +.09f*fmaxf(fmaxf(petLevel_,heart_),motion_==Motion::Notice?1.f:0.f)
               -.15f*clamp01(personality.irritation/.6f)-.05f*bored_;
    switch(motion_){
      case Motion::Glare: case Motion::Sulky: case Motion::SideEye: case Motion::Suspicious:
      case Motion::Squint: case Motion::Huff: case Motion::Hmph: case Motion::Ignore: case Motion::Pout:
      case Motion::Stare: case Motion::Tsk: case Motion::Grumble: case Motion::HmphNose: case Motion::HmphShake:
      case Motion::IgnoreSlump: want-=.13f;break;
      case Motion::MakeUp: case Motion::MakeUpShy: case Motion::MakeUpSigh: case Motion::Relief: want+=.06f;break;
      case Motion::Plead: case Motion::LookForCable: want+=.16f;break;   // puppy eyes
      case Motion::Wonder: case Motion::Stargaze: case Motion::Excited: case Motion::Surprise:
      case Motion::Hello: case Motion::Firefly: case Motion::Spark: want+=.1f;break;
      default:break;
    }
    if(st_!=Mood::AWAKE&&st_!=Mood::LOVE)want=1;
    pupil_=easeSnap(pupil_,fmaxf(.8f,fminf(1.2f,want)),1.8f,dt,.002f);
  }

  // Blick
  if (stT_ >= .72f) waking_ = false;
  if(st_==Mood::AWAKE && close_>.01f && !active) {
    tx_=(tiltOn_?.72f*tiltX_:0)+.19f*sinf(petPhase_*.5f);
    ty_=-.32f*close_+(tiltOn_?.34f*tiltY_:0);
  } else if (st_ == Mood::DIZZY) {
    // Sanft auslaufende Kreisbewegung, unabhängig vom zitternden Sensor.
    float strength = clamp01(1 - stT_ / 2.8f);
    tx_ = strength * cosf(spin_);
    ty_ = .9f * strength * sinf(spin_);
  } else if(st_==Mood::AWAKE&&woozy_>0&&!active){
    tx_=.96f*woozy_*cosf(spin_);
    ty_=.82f*woozy_*sinf(spin_)-(hangSignal_>0?1-woozy_:0);
  } else if (active) {
    tx_ = pose.x; ty_ = pose.y;
  } else if (tiltOn_ && st_ != Mood::SLEEP && st_ != Mood::MAD) {
    tx_ = tiltX_; ty_ = tiltY_;
    glanceIn_ = 1.8f; looking_ = secondLook_ = false;
  } else if (st_ == Mood::AWAKE) {
    // Kurz hochschauen, dann entweder nachsehen oder zur Mitte zurück.
    glanceIn_ -= dt;
    if (waking_) {
      tx_ = 0; ty_ = stT_ < .42f ? -.78f : 0;
    } else if (glanceIn_ <= 0) {
      if (secondLook_) {
        tx_ *= -.82f; ty_ = -.28f;
        secondLook_ = false; glanceIn_ = .45f + rnd() * .45f;
      } else if (looking_) {
        looking_ = false;
        restX_=(rnd()-.5f)*.34f; restY_=(rnd()-.5f)*.22f;
        tx_ = restX_; ty_ = restY_; glanceIn_ = 1.6f + rnd() * 3.2f;
      } else {
        looking_ = true;
        tx_ = (rnd() < .5f ? -1 : 1) * (.64f + .3f * rnd());
        ty_ = -.48f + .8f * rnd();
        secondLook_ = rnd() < .12f+.45f*personality.curiosity; glanceIn_ = .55f + rnd() * .8f;
      }
    } else if (!looking_) {
      tx_ = restX_; ty_ = restY_;
    }
  } else if (st_ == Mood::LOVE) {
    tx_ = 0; ty_ = stT_ < .22f ? -.55f : stT_ < .38f ? .18f : 0;
  } else if (st_ == Mood::MAD) {
    tx_ = madSide_ * (stT_ > 1.25f && stT_ < 1.65f ? -.24f : .85f);
    if(fume_){
      if(fumeStyle_==0){tx_+=.07f*sinf(stT_*47);ty_+=.05f*sinf(stT_*53+1);}       // shaking with rage
      else if(fumeStyle_==1){tx_=.04f*sinf(stT_*41);ty_=.1f+.12f*fabsf(sinf(stT_*5));} // glaring at you, huffing steam
      else if(stT_<1.1f){tx_=.8f*(sinf(stT_*9)>0?1:-1);ty_=0;}                      // "ugh!" left, right...
    }
    ty_ = .1f;
  }
  else if (st_ == Mood::SLEEPY) { tx_ = 0; ty_ = .35f; }
  else { tx_ = 0; ty_ = 0; }
  float k = burst ? 22 : active ? 36 : st_ == Mood::DIZZY ? 21 : (tiltOn_ ? 12 : 16);
  if(grump_>0&&!active&&st_==Mood::AWAKE){tx_=.65f*sinf(grump_*3);ty_=.33f;}
  // Gaze wander: the pupils drift on a slow, curious path around wherever
  // they are looking, a bit wider when curious.
  {
    float t=lifeT_, w=life_*(.8f+.45f*personality.curiosity);
    driftAimX_=tx_;driftAimY_=ty_;
    tx_+=w*(.085f*sinf(.41f*t)+.045f*sinf(1.07f*t+2.1f)+.02f*sinf(2.3f*t+.5f));
    ty_+=w*(.065f*sinf(.53f*t+1.3f)+.035f*sinf(1.29f*t+.4f));
  }
  // Keep the original target independent of the animated offset.
  if(st_==Mood::AWAKE&&!active&&!tiltOn_&&!waking_&&petLevel_==0&&woozy_==0){
    tx_+=.31f*gravX_;ty_+=.22f*gravY_;
  }
  tx_=fminf(1,fmaxf(-1,tx_));ty_=fminf(1,fmaxf(-1,ty_));
  gx_=pupilX_.step(gx_,tx_,1.65f*k,dt);
  gy_=pupilY_.step(gy_,ty_,1.58f*k,dt);
  tx_=driftAimX_;ty_=driftAimY_;

  float lidT = st_ == Mood::SLEEPY ? .55f + .08f * sinf(stT_ * 1.6f)
             : st_ == Mood::SLEEP  ? 1.0f
             : st_ == Mood::DIZZY  ? .12f
             : st_ == Mood::MAD    ? .30f : 0.0f;
  if (active) lidT = pose.upper;
  else if(st_==Mood::AWAKE&&grump_>0)lidT=.42f*rest::curve(grump_);
  if (waking_ && stT_ < .15f) lidT = .53f;
  lid_ = easeSnap(lid_, lidT, burst ? 19 : waking_ ? 22 : st_ == Mood::SLEEP ? 2.2f : 9, dt);
  low_ = easeSnap(low_, st_ == Mood::LOVE ? .38f : pose.lower, burst ? 18 : 10, dt);
  // Die Hülle folgt den Pupillen mit etwas Verzögerung.
  followX_ = outerX_.step(followX_,gx_,20,dt);
  followY_ = outerY_.step(followY_,gy_,19,dt);
  float stretch = .32f*(scale_-1) - .22f*lid_ - .16f*low_ + .06f*fabsf(gy_);
  flex_ = easeSnap(flex_, stretch, 16, dt);

  // Gemeinsame Bewegung im Displayraum. Die Pupillen behalten ihre eigene
  // Blickrichtung. Zeit statt Bildnummer verhindert Sprünge bei variabler FPS.
  if (burst) {
    auto smooth = [](float t) { t=clamp01(t); return t*t*(3-2*t); };
    float t = stT_;
    float room = smooth(t/.24f)*smooth((1.91f-t)/.55f);
    float swing = smooth((t-.05f)/.22f)*smooth((1.84f-t)/1.08f);
    power_=ease(power_,clamp01(.68f*impact_+.23f*duration_),6,dt);
    phase_+=2*PI_F*dt*pace_*(2.12f+.85f*power_-.52f*t);
    float phase=phase_+.15f*sinf(.61f*phase_+bias_);
    // Am unteren Umkehrpunkt stauchen, beim Hochfedern strecken.
    // Die Pupillen laufen der Bewegungsrichtung etwas hinterher.
    float ax=phase, ay=phase*1.35f+bias_+.5f*PI_F;
    if (shakeIndex_==1) { ax=phase-.5f*PI_F; ay=phase*.82f+bias_; }
    if (shakeIndex_==2) { ax=phase*.77f; ay=phase*1.14f+bias_+PI_F; }
    float x=sinf(ax), y=sinf(ay), vx=cosf(ax), vy=cosf(ay);
    float hit=smooth((y-.24f)/.72f);
    float rebound=smooth((-vy-.25f)/.75f);
    squash_=swing*(.76f+.24f*power_)*(hit-.38f*rebound);
    lagX_=-direction_*vx*swing*(8+5*power_);
    lagY_=-vy*swing*(10+6*power_);
    zoom_=1-(.14f+.19f*power_)*room;
    driftX_=direction_*(36+49*power_)*swing*x;
    driftY_=(43+65*power_)*swing*y;
  } else {
    squash_=easeSnap(squash_,0,21,dt);
    lagX_=easeSnap(lagX_,0,21,dt);
    lagY_=easeSnap(lagY_,0,21,dt);
    float sway=st_==Mood::AWAKE?woozy_:0;
    // Hover: the face bobs as if weightless, the sway trailing the bob.
    float t=lifeT_;
    float hoverX=life_*(7*gravX_+4.5f*sinf(.29f*t+.7f)+1.8f*sinf(.83f*t));
    float hoverY=life_*(5*gravY_+6.5f*sinf(.47f*t)+2.2f*sinf(1.21f*t+1.9f));
    driftX_ = easeSnap(driftX_,sway*13*sinf(spin_)+hoverX,15,dt);
    driftY_ = easeSnap(driftY_,sway*(8*cosf(spin_)-12)+drop+hoverY,15,dt);
    zoom_ = easeSnap(zoom_,size,24,dt);
  }
  heart_ = easeSnap(heart_, st_ == Mood::LOVE || motion_==Motion::Valentine ? 1 : 0, 12, dt);
  dz_ = easeSnap(dz_, st_ == Mood::DIZZY ? 1 : st_==Mood::AWAKE ? woozy_ : 0, 8, dt);
  if (st_ == Mood::DIZZY || dz_ > .05f) {
    float coast = st_ == Mood::DIZZY ? clamp01(1 - stT_ / 2.8f) : .74f*woozy_;
    spin_ = fmodf(spin_ + dt * (2 + 13 * coast * coast), 2 * PI_F);
  }
  mad_ = easeSnap(mad_, st_ == Mood::MAD ? 1 : 0, 10, dt);
  dim_ = st_ == Mood::SLEEP ? ease(dim_, .25f-.12f*depth(), 1.5f, dt) : easeSnap(dim_, 1, 18, dt);

  // A dream never resets the sleep timer or changes panel brightness.
  if(st_==Mood::SLEEP) {
    if(!peek_&&(nextDream_-=dt)<=0)dreamNow();
    if(dreamT_<4.8f) {
      dreamT_+=dt;
      dream_.sample(dreamStyle_,dreamT_,dreamSide_);
    }
  }
  // Schlaf-Zs
  if (st_ == Mood::SLEEP && (nextZ_-=dt)<=0)
    for (auto &z : zs_) if (!z.on) { nextZ_=1.4f+rnd()*2.2f; z = {300, 140, 0, 16 + rnd() * 12, true}; break; }
  for (auto &z : zs_) if (z.on && (z.t += dt) >= 3.2f) z.on = false;
}

void Eye::prepareZ(){
  // Compile the moving Zs once. No trigonometry in the pixel loop.
  glyphCount_=0;
  for(const auto& z:zs_)if(z.on){
    float size=z.s+z.t*8;
    glyphs_[glyphCount_++]={z.x+z.t*22+sinf(z.t*3)*8,z.y-z.t*30,
       size*.55f,size*.13f,fmaxf(0,1-z.t/3.2f)*.8f};
  }
  zBounds_=zRect();
  zAny_=!zBounds_.empty();
}

void Eye::prepare() {
  Pre &p = p_;
  const float oldX=p.ox,oldY=p.oy,oldRX=p.rx,oldRY=p.ry;
  p.rx = c_.eyeRadiusX * (1-.32f*flex_) * zoom_ * (1+.045f*squash_);
  p.ry = c_.eyeRadiusY * (1+flex_) * zoom_ * (1-.43f*squash_);
  static const int offsets[]={0,1,1,1,0,-1,-1,-1}, vertical[]={0,0,1,0,-1,-1,0,1};
  p.ox = CX + offsets[shift_] + 11*followX_ + driftX_ + leanX_;
  p.oy = CX + vertical[shift_] - 7 + 10*followY_ + driftY_ + bob_ + leanY_;
  // Die äußere Ellipse muss auch bei diagonalen Ausschlägen in den Kreis passen.
  if (zoom_ < 1 || driftX_ || driftY_ || leanX_ || leanY_) {
    float limit = 230-fmaxf(p.rx,p.ry);
    float dy = p.oy-CX;
    if (squash_!=0) {
      float half=p.rx+6;
      float maxY=sqrtf(fmaxf(0,limit*limit-half*half));
      dy=fmaxf(-maxY,fminf(maxY,dy));
      p.oy=CX+dy;
    }
    float room = fmaxf(0,sqrtf(fmaxf(0,limit*limit-dy*dy))-p.rx-6);
    p.ox = CX + fmaxf(-room,fminf(room,p.ox-CX));
  }
  p.split = (int)(p.ox+.5f);
  p.R = (float)c_.irisRadius;
  p.ix = p.ox + (gx_ * c_.gazeRange + lagX_) * zoom_;
  p.iy = p.oy + .09f*p.ry + (gy_ * c_.gazeRange + lagY_) * zoom_ * (1-.43f*squash_);
  p.pr = c_.pupilRadius * pupil_ * zoom_ * scale_ * (st_ == Mood::SLEEPY ? 1.15f : 1.0f) * (1 - .2f * mad_);
  p.irx = 1.0f / p.rx; p.iry = 1.0f / p.ry;
  float m = 1.5f / fminf(p.rx, p.ry);
  p.eIn2 = (1 - m) * (1 - m); p.eOut2 = (1 + m) * (1 + m);

  if(!spansReady_||oldX!=p.ox||oldY!=p.oy||oldRX!=p.rx||oldRY!=p.ry){
    buildSpans();spansReady_=true;
  }

  // bei lid=0 liegt das Lid ganz über dem Auge (kein abgeschnittener Rand)
  float lidY = p.oy - p.ry - 22 * (1 - lid_) + lid_ * (p.ry * 2 + 40);
  p.lidY0 = lidY - 24 * lid_; p.lidYc = lidY + 40 * (1 - lid_) - 6;
  p.madDip = mad_ * 55;
  float ly = p.oy + p.ry - low_ * p.ry * 1.1f;
  p.lowOn = low_ > .01f || close_>0 || wink_>0; p.lowY0 = ly + 40; p.lowYc = ly - 60 * low_;

  p.heartOn = heart_ > .02f;
  float s = heartScale();
  p.hcx = p.ix; p.htipY = p.iy + p.pr * .1f + .9f * s; p.hk = 1.6f * s;
  p.heartA = clamp01(heart_ * 1.5f) * (1 - dz_);
  p.spiralOn = dz_ > .05f; p.spiralA = dz_; p.spin = spin_;
  p.pupilA = (1-dz_)*clamp01((.72f-close_)*2.5f);
  p.lineOn = lid_ > .92f; p.lineA = (lid_ - .92f) / .08f;

  from565(c_.colWhite, p.white); from565(c_.colIris, p.iris); from565(c_.colHeart, p.heartC);

  prepareZ();
  if(p.lineOn){
    dreamOffset_=42*sinf(dreamT_*3);
    dreamBump_=rest::curve(dreamT_/.6f)*rest::curve((4.8f-dreamT_)/.8f);
    const float center=p.ox+dream_.shift,radius=.75f*p.rx+dream_.stretch;
    const float left=center-radius,w=(center+radius)-left;
    for(int x=0;x<466;++x){
      int e=x>=p.split;
      float px=x+.5f-(e?1.f:-1.f)*(p.rx+6);
      float t=(px-left)/w;
      if(t<0||t>1){arc_[x]={0,0};continue;}
      float base=p.oy+12+dream_.lift[e],arc=24+dream_.bend[e];
      float slope=4*(1-2*t)*arc/w;
      arc_[x]={base+4*t*(1-t)*arc,sqrtf(1+slope*slope)};
    }
  }
  lidMin_=1e9f;
  // Lidkanten hängen nur von der Spalte ab -> einmal pro Bild statt pro Pixel
  for (int x = 0; x < 466; x++) {
    float side = x < p.split ? -1.f : 1.f;
    float px = x + .5f - side * (p.rx + 6), dx = px - p.ox;
    float t = (px-driftX_) * (1.0f / 466.0f), bez = 2 * t * (1 - t);
    float yl = p.lidY0 + bez * (p.lidYc - p.lidY0);
    if (p.madDip > 0) { float f = (.5f - .5f * side * dx / p.rx); if (f > 0) yl += p.madDip * f; }
    ylid_[x] = yl;
    ylow_[x] = p.lowY0 + bez * (p.lowYc - p.lowY0);
    float shut=fmaxf(close_,side==winkSide_?wink_:0);
    if(shut>0) {
      // Both lids meet on a smiling arc with rounded ends. Each side
      // lifts slightly in response to the direction of the stroke.
      float u=dx/(.86f*p.rx);
      float arch=p.oy-4+15*fminf(1,u*u)-side*gx_*4;
      float half=fabsf(u)<1?15*sqrtf(1-u*u):-(fabsf(u)-1)*p.rx;
      ylid_[x]+=shut*(arch-half-ylid_[x]);
      ylow_[x]+=shut*(arch+half-ylow_[x]);
    }
    if(ylid_[x]<lidMin_)lidMin_=ylid_[x];
  }
  // Pro Auge die tiefste Oberlid- und die höchste Unterlidkante über der Augenbreite.
  // Zeilen jenseits davon haben keinen Lideinfluss und dürfen schnell gefüllt werden.
  for (int e = 0; e < 2; e++) {
    float side = e ? 1.f : -1.f, cx = p.ox + side * (p.rx + 6);
    int a = (int)(cx - p.rx - 8), b = (int)(cx + p.rx + 8) + 1;
    if (a < 0) a = 0;
    if (b > 465) b = 465;
    if (e) { if (a < p.split) a = p.split; } else if (b >= p.split) b = p.split - 1;
    // Ohne gültige Augengeometrie (z.B. negative Breite bei extremen Bewegungen) oder
    // ohne Spalten bleibt es bei der Einzelpixelrechnung: hi/lo sperren dann jede Zeile.
    float hi = -1e9f, lo = 1e9f;
    for (int x = a; x <= b; x++) {
      if (ylid_[x] > hi) hi = ylid_[x];
      if (ylow_[x] < lo) lo = ylow_[x];
    }
    if (!(p.rx > 1.f && p.ry > 1.f) || a > b) {
      // Wie bisher: nur bei offenem Lid ohne Unterlid und Dip die schnelle Füllung.
      const bool open = lid_ == 0 && !p.lowOn && p.madDip == 0;
      hi = open ? -1e9f : 1e9f; lo = open ? 1e9f : -1e9f;
    }
    ylidMax_[e] = hi; ylowMin_[e] = lo;
  }
  for (int i = 0; i < 16; i++) irisD_[i] = to565(p.iris, i & 3, i >> 2);


  // für den schnellen Zeichner: Irismitte je Auge, aktuelle Teile auswählen
  for (int e = 0; e < 2; e++) {
    float side = e ? 1.f : -1.f;
    af_[e] = p.ix + side * (p.rx + 6) - side * .29f * p.rx + side*apart_ - .5f;
    ax_[e] = (int16_t)lrintf(af_[e]);
  }
  ayf_ = p.iy - .5f; ay_ = (int16_t)lrintf(ayf_);
  // Ellipse im Zeilenrenderer: nur die Y-Distanz pro Zeile umrechnen.
  float wide=1+.14f*squash_, tall=1-.71f*squash_;
  prr_ = p.pr * (1 - heart_) * wide;
  pupilRatio_=wide/tall;
  float wcol[3] = {p.white[0], p.white[1], p.white[2]};
  for (int i = 0; i < 16; i++) pupilD_[i] = to565(wcol, i & 3, i >> 2);
  curSpiral_ = nullptr; curHeart_ = nullptr;
  if (sprites_ && p.spiralOn) {
    float a = fmodf(p.spin, 2 * PI_F); if (a < 0) a += 2 * PI_F;
    int k = (int)(a * (2 * SPIRAL_STEPS / PI_F) + .5f) % SPIRAL_STEPS;
    curSpiral_ = &spiral_[k];
  }
  if (sprites_ && p.heartOn) {
    int k = (int)lrintf((s - heartS0_) / (heartS1_ - heartS0_) * (HEART_SIZES - 1));
    if (k < 0) k = 0;
    if (k >= HEART_SIZES) k = HEART_SIZES - 1;
    curHeart_ = &heartM_[k];
  }
}

float Eye::heartScale() const {
  float pr = c_.pupilRadius * (st_ == Mood::SLEEPY ? 1.15f : 1.0f) * (1 - .2f * mad_);
  return pr * (.7f + .5f * heart_) * (1 + .06f * sinf(stT_ * 12));
}

// ---------------- vorberechnete Teile ----------------
// Spirale (schwindelig) in 32 Schritten pro Vierteldrehung und Herz (verliebt) in 20 Größen,
// jeweils als Deckkraft-Maske um die Irismitte. Kostet beim Start ~1 s und ~1 MB PSRAM.
bool Eye::buildSprites() {
  const float R = (float)c_.irisRadius, pr0 = (float)c_.pupilRadius;
  // Spirale
  const float rMax = .85f * R + 7;
  const int M = (int)ceilf(rMax) + 1, W = 2 * M + 1;
  const float kr = .85f * R / (6 * PI_F);
  for (int k = 0; k < SPIRAL_STEPS; k++) {
    uint8_t *a = bigAlloc(W * W);
    if (!a) return false;
    float spin = .5f * PI_F * k / SPIRAL_STEPS;
    for (int dy = -M; dy <= M; dy++)
      for (int dx = -M; dx <= M; dx++) {
        float d = sqrtf((float)(dx * dx + dy * dy)), v = 0;
        if (d < rMax) {
          float ang = atan2f((float)dy, (float)dx) - spin;
          ang = fmodf(ang, 2 * PI_F); if (ang < 0) ang += 2 * PI_F;
          float best = 1e9f;
          for (int n = 0; n < 3; n++) { float dd = fabsf(d - kr * (ang + 2 * PI_F * n)); if (dd < best) best = dd; }
          v = clamp01(.5f - (best - 3.5f));
        }
        a[(dy + M) * W + (dx + M)] = (uint8_t)lrintf(v * 255);
      }
    spiral_[k] = {(int16_t)-M, (int16_t)-M, (int16_t)W, (int16_t)W, a};
  }
  // Herz: Größe s pulsiert zwischen s0 und s1
  heartS0_ = pr0 * .7f * .94f; heartS1_ = pr0 * 1.2f * 1.06f;
  for (int k = 0; k < HEART_SIZES; k++) {
    float s = heartS0_ + (heartS1_ - heartS0_) * k / (HEART_SIZES - 1), hk = 1.6f * s;
    float tip = .1f * pr0 + .9f * s;                    // Herzspitze unter der Irismitte
    int x0 = -(int)ceilf(.61f * hk + 2), x1 = -x0;
    int y0 = (int)floorf(tip - 1.11f * hk - 2), y1 = (int)ceilf(tip + 2);
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    uint8_t *a = bigAlloc(w * h);
    if (!a) return false;
    for (int dy = y0; dy <= y1; dy++)
      for (int dx = x0; dx <= x1; dx++) {
        float sd = sdHeart(dx / hk, (tip - dy) / hk) * hk;
        a[(dy - y0) * w + (dx - x0)] = (uint8_t)lrintf(clamp01(.5f - sd) * 255);
      }
    heartM_[k] = {(int16_t)x0, (int16_t)y0, (int16_t)w, (int16_t)h, a};
  }
  sprites_ = true;
  return true;
}

template <class MK> static inline uint8_t maskAt(const MK *mp, int dx, int dy) {
  const MK &m = *mp;
  unsigned u = (unsigned)(dx - m.x0), v = (unsigned)(dy - m.y0);
  if (u >= (unsigned)m.w || v >= (unsigned)m.h) return 0;
  return m.a[v * m.w + u];
}

// Gleichfarbige Kacheln bleiben im Display-RAM. Klasse 0 enthält eine
// Kante oder Mischfarbe und muss bei jeder Bewegung übertragen werden.
bool Eye::classify(Coverage &map) const {
  if (orbitY_!=0||wink_>0||close_>.31f || squash_!=0 || zAny_ || p_.lineOn || heart_ != 0 || dz_ != 0 || !sprites_) return false;
  const float radius = TILE*.707107f + .5f;
  float outer = prr_+radius, inner = fmaxf(0,prr_-radius);
  // Reduce each row of tiles to two conservative horizontal intervals
  // per eye. Reuse these bounds across all columns instead of scanning
  // every pixel row again for each of the 30 columns.
  Span ranges[GRID][2];
  for(int j=0;j<GRID;++j)for(int e=0;e<2;++e) {
    Span &r=ranges[j][e]; r=spans_[j*TILE][e];
    for(int y=j*TILE+1;y<(j+1)*TILE && y<466;++y) {
      const Span &s=spans_[y][e];
      if(s.o0<r.o0)r.o0=s.o0;
      if(s.o1>r.o1)r.o1=s.o1;
      if(s.i0>r.i0)r.i0=s.i0;
      if(s.i1<r.i1)r.i1=s.i1;
    }
  }
  for (int i=0; i<GRID; ++i) {
    int x=i*TILE, right=x+TILE-1;
    if (right>465) right=465;
    float minTop=500, maxTop=-500, minBottom=500, maxBottom=-500;
    for (int col=x; col<=right; ++col) {
      float a=ylid_[col], b=p_.lowOn ? ylow_[col] : 500;
      if (a<minTop) minTop=a;
      if (a>maxTop) maxTop=a;
      if (b<minBottom) minBottom=b;
      if (b>maxBottom) maxBottom=b;
    }
    int e=x>=p_.split;
    float dx=x+(TILE-1)*.5f-af_[e];
    for (int j=0; j<GRID; ++j) {
      int y=j*TILE, bottom=y+TILE-1;
      if (bottom>465) bottom=465;
      uint8_t &cell=map.cells[j][i];
      cell=1; // schwarz
      if (bottom+1<=minTop || y>=maxBottom) continue;
      if ((right>=p_.split)!=e) { cell=0; continue; }
      const Span &r=ranges[j][e];
      if(right<r.o0 || x>r.o1) continue;
      bool inside=x>=r.i0 && right<=r.i1;
      cell=0;
      if (!inside || y<maxTop || bottom+1>minBottom) continue;
      float dy=y+(TILE-1)*.5f-ayf_, d2=dx*dx+dy*dy;
      if (d2>outer*outer) cell=2;
      if (d2<inner*inner) cell=3;
    }
  }
  return true;
}

uint32_t Eye::outlineKey() const {
  uint32_t h = hmix(2166136261u,followX_,16777216);
  h=hmix(h,orbitY_,4096);h=hmix(h,apart_,4096);h=hmix(h,peek_,4096);
  h=hmix(h,shift_,1);h=hmix(h,wink_*winkSide_,65536);
  h = hmix(h,followY_,16777216);
  h=hmix(h,leanX_,4096);h=hmix(h,leanY_,4096);
  if(st_==Mood::SLEEP) {
    if(dreaming())h=hmix(h,dreamT_,1024);
    h=hmix(h,dream_.shift,512);h=hmix(h,dream_.stretch,512);
    for(int e=0;e<2;++e){h=hmix(h,dream_.lift[e],512);h=hmix(h,dream_.bend[e],512);}
  }
  h=hmix(h,close_,65536);h=hmix(h,bob_,4096);
  if(close_>0)h=hmix(h,gx_,8192);
  h = hmix(h,driftX_,65536);
  h = hmix(h,driftY_,65536);
  h = hmix(h,zoom_,16777216);
  h = hmix(h,squash_,16777216);
  h = hmix(h,lagX_,65536);
  h = hmix(h,lagY_,65536);
  return hmix(h,flex_,16777216);
}
uint32_t Eye::shapeKey() const {
  uint32_t h = outlineKey();
  h = hmix(h, lid_, 8192); h = hmix(h, low_, 8192); h = hmix(h, mad_, 8192);
  h = hmix(h, (float)st_, 1); h = hmix(h, sprites_ ? 1.f : 0.f, 1);
  return h;
}
uint32_t Eye::overlayKey() const {
  uint32_t h = outlineKey();
  h = hmix(h, scale_, 8192); h = hmix(h, pupil_, 8192);
  h = hmix(h, gx_, 8192); h = hmix(h, gy_, 8192); h = hmix(h, mad_, 8192); h = hmix(h, heart_, 8192); h = hmix(h, dz_, 8192);
  if (dz_ > .05f) h = hmix(h, fmodf(spin_, 2 * PI_F), 8192);
  if (heart_ > .02f) h = hmix(h, sinf(stT_ * 12), 8192);
  return h;
}
uint32_t Eye::zKey() const {
  uint32_t h = 2166136261u;
  for (auto &z : zs_) if (z.on) { h = hmix(h, z.t, 8192); h = hmix(h, z.s, 64); }
  return h;
}
Rect Eye::zRect() const {
  Rect r = {0, 0, -1, -1};
  for (auto &z : zs_) if (z.on) {
    float sz = z.s + z.t * 8, zx = z.x + z.t * 22 + sinf(z.t * 3) * 8, zy = z.y - z.t * 30;
    Rect q = {(int16_t)(zx - 4), (int16_t)(zy - sz * .55f - 4), (int16_t)(zx + sz * .55f + 4), (int16_t)(zy + 4)};
    if (r.empty()) r = q;
    else {
      if (q.x0 < r.x0) r.x0 = q.x0;
      if (q.y0 < r.y0) r.y0 = q.y0;
      if (q.x1 > r.x1) r.x1 = q.x1;
      if (q.y1 > r.y1) r.y1 = q.y1;
    }
  }
  if (!r.empty()) {
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > 465) r.x1 = 465;
    if (r.y1 > 465) r.y1 = 465;
  }
  return r;
}

bool Eye::lidBands(Rect &upper, Rect &lower) const {
  if (close_>0 || zAny_ || p_.lineOn || st_ == Mood::SLEEP) return false;
  upper = lower = contentRect();
  upper.y0 = lower.y0 = 466; upper.y1 = lower.y1 = -1;
  for (int x = upper.x0; x <= upper.x1; ++x) {
    const int top = (int)ylid_[x], bottom = p_.lowOn ? (int)ylow_[x] : (int)(p_.oy+p_.ry+4);
    if (top-2 < upper.y0) upper.y0 = top-2;
    if (top+2 > upper.y1) upper.y1 = top+2;
    if (bottom-2 < lower.y0) lower.y0 = bottom-2;
    if (bottom+2 > lower.y1) lower.y1 = bottom+2;
  }
  return true;
}

// Quadrat knapp innerhalb des voll gedeckten Kreises, auch bei Subpixelbewegung.
Rect Eye::solidCore(int e) const {
  if (!sprites_ || squash_!=0 || heart_ != 0 || dz_ != 0 || prr_ < 28) return {0,0,-1,-1};
  const int d = (int)((prr_-2)*.7071f);
  return {(int16_t)(ax_[e]-d),(int16_t)(ay_-d),(int16_t)(ax_[e]+d),(int16_t)(ay_+d)};
}

Rect Eye::overlayRect(int e) const {
  int ext = (int)ceilf(fmaxf(prr_,prr_/pupilRatio_)) + 3;
  int x0 = -ext, y0 = -ext, x1 = ext, y1 = ext;
  const Mask *ms[2] = {curSpiral_, curHeart_};
  for (const Mask *m : ms) if (m) {
    if (m->x0 - 1 < x0) x0 = m->x0 - 1;
    if (m->y0 - 1 < y0) y0 = m->y0 - 1;
    if (m->x0 + m->w + 1 > x1) x1 = m->x0 + m->w + 1;
    if (m->y0 + m->h + 1 > y1) y1 = m->y0 + m->h + 1;
  }
  if (!sprites_) {                                     // ohne Teile: wie früher großzügig
    int b = (int)ceilf(fmaxf(p_.R + 7, 2 * p_.hk)) + 2;
    x0 = y0 = -b; x1 = y1 = b;
  }
  Rect r = {(int16_t)(ax_[e] + x0), (int16_t)(ay_ + y0), (int16_t)(ax_[e] + x1), (int16_t)(ay_ + y1)};
  if (r.x0 < 0) r.x0 = 0;
  if (r.y0 < 0) r.y0 = 0;
  if (r.x1 > 465) r.x1 = 465;
  if (r.y1 > 465) r.y1 = 465;
  return r;
}

// Schneller Zeichner: gleiches Ergebnis wie shade(), aber ohne teure Rechnungen
// (Spirale/Herz aus den Masken, Pupille, Lider und Augenrand mit Abkürzungen).
float Eye::pupilEdgeScale(float fy2) const {
  if (squash_==0 || prr_<.5f) return 1;
  float s2=fminf(1.f,fy2/(prr_*prr_));
  return 1.f/sqrtf(1+(pupilRatio_*pupilRatio_-1)*s2);
}

void Eye::renderRow(int y, int x0, int x1, uint16_t *out, int step) const {
  const Pre &p = p_;
  // Die geschlossene Lidlinie liegt nur zwischen oy+12 und oy+36 (Radius 5).
  bool lineRow = p.lineOn && y >= p.oy - 32 && y <= p.oy + 64;
  bool zRow = zAny_ && y >= zBounds_.y0 && y <= zBounds_.y1 &&
              x1 >= zBounds_.x0 && x0 <= zBounds_.x1;
  if (!sprites_ || orbitY_!=0) {
    for (int x = x0; x <= x1; x++, out += step) *out = shade(x, y);
    return;
  }
  if (!lineRow && !zRow) { renderFast(y, x0, x1, out, step); return; }
  // Only the closed-lid line and the Zs need the exact per-pixel shader. Everything
  // else on the row, the eye bodies included, goes through the fast path.
  int lo[8], hi[8], n = 0;
  const float py = y + .5f;
  if (lineRow) {
    const float center = p.ox + dream_.shift, radius = .75f*p.rx + dream_.stretch;
    const float half = fmaxf(radius + 6, 70.f);   // stroke ends, dream bump and peek pupil
    for (int e = 0; e < 2; ++e) {
      const float base = p.oy + 12 + dream_.lift[e], arc = 24 + dream_.bend[e];
      if (py < base + fminf(arc, 0.f) - 20 || py > base + fmaxf(arc + 8, 38.f)) continue;   // curve either way, peek ellipse
      const float shift = (e ? 1.f : -1.f)*(p.rx+6) - .5f;
      int a = (int)floorf(center - half + shift), b = (int)ceilf(center + half + shift);
      if (e) { if (a < p.split) a = p.split; } else if (b >= p.split) b = p.split - 1;
      if (a <= b) { lo[n] = a; hi[n] = b; ++n; }
    }
  }
  if(zRow)for(int k=0;k<glyphCount_;k++){
    const auto &g=glyphs_[k];
    const float zx=g.x,zy=g.y,h=g.h,wv=g.width;
    if (py < zy - h - wv - 1 || py > zy + wv + 1) continue;
    lo[n] = (int)floorf(zx - wv - 1); hi[n] = (int)ceilf(zx + h + wv + 1); ++n;
  }
  for (int i = 1; i < n; ++i)                      // sort the few intervals by start
    for (int j = i; j > 0 && lo[j] < lo[j-1]; --j) { int t = lo[j]; lo[j] = lo[j-1]; lo[j-1] = t; t = hi[j]; hi[j] = hi[j-1]; hi[j-1] = t; }
  int x = x0;
  for (int i = 0; i < n && x <= x1; ++i) {
    int a = lo[i] > x ? lo[i] : x, b = hi[i] < x1 ? hi[i] : x1;
    if (b < a) continue;
    if (a > x) { renderFast(y, x, a - 1, out, step); out += step * (a - x); x = a; }
    for (; x <= b; x++, out += step) *out = shade(x, y);
  }
  if (x <= x1) renderFast(y, x, x1, out, step);
}

// Der ESP32-S3 hat weder Wurzel- noch Divisionsbefehl in Hardware: sqrtf und / kosten dort
// hunderte Takte. Für die weichen Kantenpixel genügt 1/sqrt per Newton (drei Schritte, ~1 ulp).
static inline float frsqrt(float v) {
  uint32_t i; memcpy(&i, &v, 4);
  i = 0x5f375a86u - (i >> 1);
  float y; memcpy(&y, &i, 4);
  const float h = .5f * v;
  y = y * (1.5f - h * y * y);
  y = y * (1.5f - h * y * y);
  y = y * (1.5f - h * y * y);
  return y;
}
static inline float fsqrt(float v) { return v > 0 ? v * frsqrt(v) : 0.f; }

// Zeilen mit Schrittweite 1 zweipixelweise (32 Bit) schreiben: auf dem ESP32-S3 sind die
// Einzelpixel-Schleifen sonst der Engpass. pal zeigt auf die 4 Dither-Farben der Zeile.
static inline void fillRun(uint16_t *&out, int step, int x, int n, const uint16_t *pal) {
  if (n <= 0) return;
  if (step != 1) { for (; n > 0; --n, ++x, out += step) *out = pal[x & 3]; return; }
  if ((uintptr_t)out & 2) { *out++ = pal[x & 3]; ++x; --n; }
  const uint32_t w0 = pal[x & 3] | ((uint32_t)pal[(x + 1) & 3] << 16);
  const uint32_t w1 = pal[(x + 2) & 3] | ((uint32_t)pal[(x + 3) & 3] << 16);
  uint16_t *a = (uint16_t *)__builtin_assume_aligned(out, 4);
  for (; n >= 4; n -= 4, x += 4, a += 4) { memcpy(a, &w0, 4); memcpy(a + 2, &w1, 4); }
  out = a;
  for (; n > 0; --n, ++x) *out++ = pal[x & 3];
}
static inline void zeroRun(uint16_t *&out, int step, int n) {
  if (n <= 0) return;
  if (step != 1) { for (; n > 0; --n, out += step) *out = 0; return; }
  if ((uintptr_t)out & 2) { *out++ = 0; --n; }
  const uint32_t z = 0;
  uint16_t *a = (uint16_t *)__builtin_assume_aligned(out, 4);
  for (; n >= 2; n -= 2, a += 2) memcpy(a, &z, 4);
  out = a;
  if (n > 0) *out++ = 0;
}

void Eye::renderFast(int y, int x0, int x1, uint16_t *out, int step) const {
  const Pre &p = p_;
  const float py = y + .5f;
  if(py<=lidMin_-.5f){zeroRun(out,step,x1-x0+1);return;}
  // Gleichmäßige Kantenglättung auch bei flachen Pupillen.
  const float aa = squash_==0 ? 1.f : fmaxf(1.f,pupilRatio_);
  const float prIn=prr_-.5f*aa, prOut=prr_+.5f*aa;
  const float prIn2=prIn>0 ? prIn*prIn : -1.f, prOut2=prOut*prOut;
  const bool pupilOn = p.pupilA > 0 && heart_ < .999f;
  const bool pupilFlat = pupilOn && p.pupilA >= 1 && !curSpiral_ && !curHeart_;
  const float fy=(y-ayf_)*pupilRatio_, fy2=fy*fy;
  const float invAA = squash_==0 ? 1.f : pupilEdgeScale(fy2);
  const int dy = y - ay_;
  const int ybase = (y & 3) * 4;
  // Eine Vierteldrehung speichern, den Rest durch Achsentausch lesen.
  const int turn = curSpiral_ ? ((int)(spin_ * (2 * SPIRAL_STEPS / PI_F) + .5f) / SPIRAL_STEPS) & 3 : 0;
  // Lider und Zwinkern werden zeilenweise geprüft: nur Zeilen, die ein Lid berührt,
  // brauchen die Einzelpixelrechnung.
  bool lidFree[2];
  for (int e2 = 0; e2 < 2; ++e2)
    lidFree[e2] = py >= ylidMax_[e2] + .5f && (!p.lowOn || py <= ylowMin_[e2] - .5f);
  const bool flat = pupilFlat && wink_ <= 0;
  // Innenbereich einer Pupillen-Zeile in drei Farbflächen und zwei AA-Ränder teilen.
  float outer=-1,inner=0;
  auto fillInterior = [&](int x, int last, float cx) {
    auto fillTo = [&](int end, const uint16_t *palette) {
      if (end > last+1) end = last+1;
      if (x < end) { fillRun(out, step, x, end - x, palette + ybase); x = end; }
    };
    if (fy2 < prOut2) {
      if(outer<0){outer=sqrtf(prOut2-fy2);inner=sqrtf(fmaxf(0,prIn2-fy2));}
      auto edgeTo = [&](int end) {
        for (; x < end && x <= last; ++x, out += step) {
          float dx=x-cx, a=clamp01(.5f+(prr_-fsqrt(dx*dx+fy2))*invAA);
          float rgb[3] = {p.iris[0],p.iris[1],p.iris[2]};
          mix3(rgb,p.white,a);
          *out = to565(rgb,x,y);
        }
      };
      fillTo((int)(cx-outer),irisD_);
      edgeTo((int)(cx-inner)+1);
      fillTo((int)(cx+inner),pupilD_);
      edgeTo((int)(cx+outer)+1);
    }
    fillTo(last+1,irisD_);
  };
  const bool solidSpin = curSpiral_ && p.spiralA == 1 && !curHeart_;
  // Heart or spiral without a pupil: the interior is plain iris except inside the mask box.
  const bool maskOnly = !pupilOn && (curHeart_ || curSpiral_);
  int bx0 = 0, bx1 = -1, by0 = 0, by1 = -1;
  if (maskOnly) {
    bx0 = by0 = 1 << 20; bx1 = by1 = -(1 << 20);
    if (curHeart_) {
      bx0 = curHeart_->x0; bx1 = curHeart_->x0 + curHeart_->w - 1;
      by0 = curHeart_->y0; by1 = curHeart_->y0 + curHeart_->h - 1;
    }
    if (curSpiral_) {                               // any quarter turn fits in a square
      const Mask &m = *curSpiral_;
      int ext = 0;
      const int edge[4] = {m.x0, m.x0 + m.w - 1, m.y0, m.y0 + m.h - 1};
      for (int v : edge) { int a = v < 0 ? -v : v; if (a > ext) ext = a; }
      if (-ext < bx0) bx0 = -ext;
      if (ext > bx1) bx1 = ext;
      if (-ext < by0) by0 = -ext;
      if (ext > by1) by1 = ext;
    }
  }
  const bool rowHit = maskOnly && dy >= by0 && dy <= by1;
  // Fully covered heart pixels are one dithered color per row phase.
  uint16_t heartD[4] = {0, 0, 0, 0};
  const bool solidHeart = curHeart_ && !curSpiral_ && p.heartA >= 1;
  if (solidHeart) for (int k = 0; k < 4; ++k) heartD[k] = to565(p.heartC, k, y);
  for (int x = x0; x <= x1; x++, out += step) {
    const int e = x >= p.split;
    const Span &sp = spans_[y][e];
    if (x < sp.o0 || x > sp.o1) {
      // Leere Spalten am Stück nullen: bis zum Spannenanfang bzw. bis zum Ende dieses Auges.
      int end = x < sp.o0 ? sp.o0 - 1 : x1;
      if (end > x1) end = x1;
      if (!e && end >= p.split) end = p.split - 1;
      if (end < x) end = x;
      zeroRun(out, step, end - x + 1);
      x = end; out -= step;                          // the loop head advances again
      continue;
    }
    // Bei offenen Augen nur die weichen Ränder einzeln mischen.
    if (flat && lidFree[e] && x>=sp.i0 && x<=sp.i1) {
      int end = sp.i1 < x1 ? sp.i1 : x1;
      if (!e && end>=p.split) end=p.split-1;
      fillInterior(x,end,af_[e]);
      x=end;
      out-=step; // Schleifenkopf erhöht den Zeiger erneut.
      continue;
    }
    if (maskOnly && lidFree[e] && x >= sp.i0 && x <= sp.i1) {
      const int hx0 = ax_[e] + bx0, hx1 = ax_[e] + bx1;
      if (!(rowHit && x >= hx0 && x <= hx1)) {
        int end = sp.i1 < x1 ? sp.i1 : x1;
        if (!e && end >= p.split) end = p.split - 1;
        const int to = (!rowHit || x > hx1) ? end : (hx0 - 1 < end ? hx0 - 1 : end);
        if (to >= x) {
          fillRun(out, step, x, to - x + 1, irisD_ + ybase);
          x = to; out -= step;                       // the loop head advances again
          continue;
        }
      }
      // Opaque sprite interiors need neither lid math nor ellipse coverage.
      // Keep fractional mask pixels on the same blend and dither formula.
      if(rowHit&&x>=hx0&&x<=hx1&&(solidSpin||solidHeart)){
        int end=sp.i1<x1?sp.i1:x1;
        if(!e&&end>=p.split)end=p.split-1;
        if(end>hx1)end=hx1;
        const uint16_t *solid=solidSpin?pupilD_+ybase:heartD;
        const float *ink=solidSpin?p.white:p.heartC;
        for(;x<=end;++x,out+=step){
          int dx=x-ax_[e];
          uint8_t a;
          if(solidHeart)a=maskAt(curHeart_,dx,dy);
          else switch(turn){
            case 0:a=maskAt(curSpiral_,dx,dy);break;
            case 1:a=maskAt(curSpiral_,dy,-dx);break;
            case 2:a=maskAt(curSpiral_,-dx,-dy);break;
            default:a=maskAt(curSpiral_,-dy,dx);break;
          }
          if(!a)*out=irisD_[ybase+(x&3)];
          else if(a==255)*out=solid[x&3];
          else{
            float rgb[3]={p.iris[0],p.iris[1],p.iris[2]};
            mix3(rgb,ink,a*(1/255.f));*out=to565(rgb,x,y);
          }
        }
        --x;out-=step;continue;
      }
    }
    const float yl = ylid_[x];
    if (py <= yl - .5f) { *out = 0; continue; }
    float lc = yl - py + .5f; if (lc < 0) lc = 0;
    if (p.lowOn) {
      float l2 = py - ylow_[x] + .5f;
      if (l2 >= 1) { *out = 0; continue; }
      if (l2 > lc) lc = l2;
    }
    float eyeCov = 1;
    if (x < sp.i0 || x > sp.i1) {                      // Augenrand: weiche Kante
      float side = e ? 1.f : -1.f;
      float dx = x + .5f - side * (p.rx + 6) - p.ox, dyy = py - p.oy;
      float ex = (.9553365f * dx + side * .2955202f * dyy) * p.irx;
      float ey = (.9553365f * dyy - side * .2955202f * dx) * p.iry;
      float e2 = ex * ex + ey * ey;
      if (e2 >= p.eOut2) { *out = 0; continue; }
      if (e2 > p.eIn2) {
        float ee = fsqrt(e2), gxx = ex * p.irx, gyy = ey * p.iry;
        eyeCov = clamp01(.5f - (ee - 1) * ee * frsqrt(gxx * gxx + gyy * gyy));
      }
    }
    // Pupille (genau gerechnet), Spirale und Herz (aus Masken)
    float pc = 0;
    if (pupilOn) {
      float fx = x - af_[e], d2 = fx * fx + fy2;
      if (d2 < prOut2) pc = d2 <= prIn2 ? 1.f : clamp01((prr_-fsqrt(d2))*invAA+.5f);
    }
    if(wink_>0&&winkSide_==(e?1:-1))pc*=clamp01((.72f-wink_)*2.5f);
    const int dx = x - ax_[e];
    uint8_t sa = 0;
    if (curSpiral_) {
      switch (turn) {
        case 0: sa = maskAt(curSpiral_, dx, dy); break;
        case 1: sa = maskAt(curSpiral_, dy, -dx); break;
        case 2: sa = maskAt(curSpiral_, -dx, -dy); break;
        default: sa = maskAt(curSpiral_, -dy, dx); break;
      }
    }
    uint8_t ha = curHeart_ ? maskAt(curHeart_, dx, dy) : 0;
    if (lc == 0 && eyeCov == 1) {
      if (pc == 0 && !sa && !ha) { *out = irisD_[ybase + (x & 3)]; continue; }
      if (solidHeart && ha == 255 && pc == 0) { *out = heartD[x & 3]; continue; }
      if ((pc == 1 && pupilFlat) || (solidSpin && sa == 255))  { *out = pupilD_[ybase + (x & 3)]; continue; }
    }
    float col[3] = {p.iris[0], p.iris[1], p.iris[2]};
    if (sa) mix3(col, p.white, sa * (1 / 255.f) * p.spiralA);
    if (pc > 0) mix3(col, p.white, pc * p.pupilA);
    if (ha) mix3(col, p.heartC, ha * (1 / 255.f) * p.heartA);
    float keep = (1 - lc) * eyeCov;
    col[0] *= keep; col[1] *= keep; col[2] *= keep;
    *out = to565(col, x, y);
  }
}

void Eye::debugState(char *buf, int n) const {
  const Pre &p = p_;
  const float py = p.oy;                      // Zeile durch die Augenmitte
  const bool free0 = py >= ylidMax_[0] + .5f && (!p.lowOn || py <= ylowMin_[0] - .5f);
  const bool pupilOn = p.pupilA > 0 && heart_ < .999f;
  const bool pupilFlat = pupilOn && p.pupilA >= 1 && !curSpiral_ && !curHeart_;
  const int sp0i = spans_[(int)py][0].i0, sp0j = spans_[(int)py][0].i1;
  snprintf(buf, n, "sprites %d orbit %.1f lid %.2f low %.2f mad %.2f squash %.2f heart %.2f dz %.2f wink %.2f close %.2f lowOn %d "
           "pupilA %.2f pupilFlat %d lineOn %d zAny %d | oy %.0f rx %.0f ry %.0f ylidMax %.0f ylowMin %.0f lidFree %d flatOK %d | span %d..%d",
           (int)sprites_, orbitY_, lid_, low_, mad_, squash_, heart_, dz_, wink_, close_, (int)p.lowOn,
           p.pupilA, (int)pupilFlat, (int)p.lineOn, (int)zAny_, p.oy, p.rx, p.ry, ylidMax_[0], ylowMin_[0],
           (int)free0, (int)(pupilFlat && wink_ <= 0 && free0), sp0i, sp0j);
}

Rect Eye::contentRect() const {
  const Pre &p = p_;
  float extent = fmaxf(p.rx,p.ry) + 3;
  if(close_>=.995f)extent=46;
  float width = p.rx + 9 + sqrtf(.912668f*p.rx*p.rx + .087332f*p.ry*p.ry);
  Rect r = {(int16_t)(p.ox-width), (int16_t)(p.oy-extent), (int16_t)(p.ox+width), (int16_t)(p.oy+extent)};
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
  float side = x < p.split ? -1.f : 1.f;
  float px = x + .5f - side*(p.rx+6), py = y + .5f;
  float col[3] = {0, 0, 0};
  float dx = px - p.ox, dy = py - p.oy;
  const bool extras = p.lineOn || zAny_;   // Schlaf-Linie oder Zs: dann keine Abkürzungen
  const Span &sp = spans_[y][x >= p.split];
  float eyeCov;
  if (x < sp.o0 || x > sp.o1 || py<=ylid_[x]-.5f) {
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
    float idx = px - p.ix + side*.29f*p.rx-side*apart_, idy = py - p.iy-side*orbitY_;
    float d2 = idx*idx + idy*idy;
    float bound = fmaxf(p.heartOn ? 2*p.hk : p.R+7, fmaxf(prr_,prr_/pupilRatio_)+3);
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
      if (p.pupilA > 0 && heart_ < .999f) {
        float fy=idy*pupilRatio_;
        float coverage=clamp01(.5f+(prr_-sqrtf(idx*idx+fy*fy))*pupilEdgeScale(fy*fy));
        mix3(col,p.white,coverage*p.pupilA*(winkSide_==(x>=p.split?1:-1)?clamp01((.72f-wink_)*2.5f):1.f));
      }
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
  if (p.lineOn && py>=p.oy-32 && py<=p.oy+65) {
    int index=side>0;
    float center=p.ox+dream_.shift;
    float radius=.75f*p.rx+dream_.stretch;
    float base=p.oy+12+dream_.lift[index], arc=24+dream_.bend[index];
    const ArcSample &a=arc_[x];
    float stroke=0;
    if(a.norm>0){
      const float d=fabsf(py-a.y);
      if(d<5.5f*a.norm)stroke=d<=4.5f*a.norm?1.f:clamp01(5.5f-d/a.norm);
    }else{
      float ex2=px<center?center-radius:center+radius;
      float d2=(px-ex2)*(px-ex2)+(py-base)*(py-base);
      if(d2<30.25f)stroke=d2<=20.25f?1.f:clamp01(5.5f-sqrtf(d2));
    }
    if(peek_>0&&index==0){
      float a=rest::curve(peek_/.4f)*rest::curve((1.45f-peek_)/.34f);
      float u=(px-center)/radius,v=(py-base-10)/26;
      float pupil=clamp01(14-hypotf(px-center-9,py-base-9));
      stroke+=(clamp01((1-u*u-v*v)*15)*(1-pupil)-stroke)*a;
    }else if(dreaming()){
      float dx=px-center-dreamOffset_;
      float bump=dreamBump_;
      float tt=(px-(center-radius))/((center+radius)-(center-radius));
      if(fabsf(dx)<22)stroke=fmaxf(stroke,bump*clamp01(11-hypotf(dx,py-base-4*tt*(1-tt)*arc+4)));
    }
    mix3(col,p.iris,stroke*p.lineA);
  }

  px = x + .5f;
  // --- Zs beim Schlafen ---
  for(int k=0;k<glyphCount_;++k){
    const auto &g=glyphs_[k];
    float zx=g.x,zy=g.y,h=g.h,wv=g.width;
    if(px<zx-wv||px>zx+h+wv||py<zy-h-wv||py>zy+wv)continue;
    float dd=fminf(segDist2(px,py,zx,zy-h,zx+h,zy-h),
             fminf(segDist2(px,py,zx+h,zy-h,zx,zy),segDist2(px,py,zx,zy,zx+h,zy)));
    const float edge=wv*.5f+.5f;
    if(dd<edge*edge)mix3(col,p.iris,clamp01(edge-sqrtf(dd))*g.alpha);
  }
  return to565(col, x, y);
}
