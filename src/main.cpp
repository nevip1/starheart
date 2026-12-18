// Starheart – Firmware V1
// Auge schaut sich um, folgt der Neigung, Herz beim Antippen,
// wechselnde Reaktionen beim Schütteln, wird müde und schläft ein.
//
// Serielle Befehle (VS Code: Stecker-Symbol "Serial Monitor", 115200 Baud):
//   t = antippen   s = schütteln   z = müde   i = Sensorwerte   r0..r3 = Drehung testen
#include <Arduino.h>
#include <driver/uart.h>
#include <esp_sleep.h>
#include <esp_attr.h>
#if __has_include("soc/usb_serial_jtag_reg.h")
#include "soc/usb_serial_jtag_reg.h"
#endif
#include <driver/rtc_io.h>
#include <cstring>
#include <cstddef>
#include <Wire.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include "board.h"
#include "eye_config.h"
#include "eye.h"
#include "cloud.h"
#include "star_time.h"
#include "jolts.h"
#include "handling.h"
#include "motion_health.h"
#include "hold_ring.h"
static HoldRing ring;
static Orientation orientation;
static bool saveUpright=false;
static float handed=0;
static void loadUpright(){
  Preferences prefs;
  if(!prefs.begin("starheart",true))return;
  float axis[3]={};
  size_t bytes=prefs.getBytesLength("upright");
  if(bytes==sizeof(axis)||bytes==2*sizeof(float))
    prefs.getBytes("upright",axis,bytes);
  prefs.end();
  float norm=axis[0]*axis[0]+axis[1]*axis[1];
  if(norm>.99f&&norm<1.01f){
    if(fabsf(axis[2])==1)handed=axis[2];
    orientation.ux=axis[0];orientation.uy=axis[1];orientation.ready=true;
  }
}
static bool storeUpright(){
  saveUpright=false;
  float axis[]={orientation.ux,orientation.uy,handed};
  Preferences prefs;
  bool saved=false;
  if(prefs.begin("starheart",false)){
    saved=prefs.putBytes("upright",axis,sizeof(axis))==sizeof(axis);
    prefs.end();
  }
  Serial.println(saved?"Upright saved":"Upright valid for this session only");
  return saved;
}
#include "display.h"
#include "inputs.h"
#include "ui.h"
#include "boot_intro.h"

static EyeConfig CFG;
static Eye eye(CFG);
static Body body;
static Memories savedBond;
static uint32_t lastClock=0,lastSave=0;
static bool networkClock=false,holidayReplay=false,giftPending=false;
static void refreshClock(bool sync=false){
  Calendar c;int seconds=0;
  if(sync)networkClock=true;
  bool online=networkClock&&starTime::local(time(nullptr),c,seconds);
  if(online&&sync){
    if(!localClock::set(c,seconds))Serial.println("RTC write failed; using network time");
  }
  if(online||localClock::read(c)){
    eye.clock=c;ui::showClock(c);
    if(holidayReplay&&!starTime::christmas(c)){
      Preferences p;
      if(p.begin("starheart",false)){
        if(!p.isKey("xmas")||p.remove("xmas"))holidayReplay=false;
        p.end();
      }
    }
  }
  lastClock=millis();
}
#include "wake_hold.h"
#include <WiFi.h>
static bool pocket=false,standbyMode=false;
static WakeHold wakeHold;
static CableWake cableWake;
static RTC_NOINIT_ATTR uint32_t restartToken;
static constexpr uint32_t cableToken=0x53544342;
static bool hostPower=false;
static bool onCable(){return hostPower||ui::cell.powered();}
// A USB data host transmits frames even with the serial monitor closed.
// Wall adapters need the battery step detector instead.
static void pollHost(uint32_t now){
#if defined(USB_SERIAL_JTAG_FRAM_NUM_REG) && defined(REG_READ)
  static bool init=false;
  static uint32_t prev=0,last=0,seen=0;
  if(now-last<75)return;
  last=now;
  uint32_t frame=REG_READ(USB_SERIAL_JTAG_FRAM_NUM_REG)&0x7ff;
  if(init&&frame!=prev){hostPower=true;seen=now;}
  else if(now-seen>1300)hostPower=false;
  prev=frame;init=true;
#else
  (void)now;
#endif
}
static void remember(bool load=false,bool force=false){
  if(!load){
    eye.memory.mood=uint8_t(eye.personality.irritation*255);
    if(!memcmp(&eye.memory,&savedBond,sizeof savedBond))return;
    if(!force&&millis()-lastSave<30000)return;
    lastSave=millis();
  }
  Preferences p;
  if(!p.begin("starheart",load))return;
  if(load){
    Memories m;
    size_t len=p.getBytesLength("bond");
    // Earlier versions stored just the first four fields.
    if(len==sizeof m||len==offsetof(Memories,gestures)||len==offsetof(Memories,lastMinute)){
      p.getBytes("bond",&m,len);
      if(m.valid())eye.memory=savedBond=m;
    }
  }else if(p.putBytes("bond",&eye.memory,sizeof eye.memory)==sizeof eye.memory)savedBond=eye.memory;
  p.end();
}
static uint8_t rot = SCREEN_ROTATION;
// Zwei Streifen im internen RAM, auch bei gedrehtem Display.
static constexpr int BAND_PIXELS = 8192;
static uint16_t *bands[2] = {};
static uint16_t *fb = nullptr;
static bool parallel = false;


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
// Gezeichnet wird zeilenweise in Augen-Koordinaten; wohin ein Pixel im Bildpuffer
// muss, hängt von der Drehung ab (Startpunkt + Schrittweite pro Pixel).
static Rect s_phys, s_log;                    // aktueller Auftrag: Display- und Augen-Rechteck
static uint32_t s_bandTime;
static volatile int s_workEnd;                // letzte Zeile des Arbeiter-Kerns (Augen-Koordinaten)
static float s_rowW = 1.f, s_rowM = 1.f;      // gleitende µs pro Zeile: Kern 0 / Kern 1
static SemaphoreHandle_t s_go, s_done;

static Rect toLog(const Rect &r) {
  int ax, ay, bx, by;
  physToLog(r.x0, r.y0, ax, ay); physToLog(r.x1, r.y1, bx, by);
  return {(int16_t)min(ax, bx), (int16_t)min(ay, by), (int16_t)max(ax, bx), (int16_t)max(ay, by)};
}
static uint16_t rowBuf[2][LCD_W > LCD_H ? LCD_W : LCD_H];   // je Kern eine Zeile
static uint32_t boltStart=0;
static int boltFrame=-1;
static bool reverseBolt=false;
// Time is latched once per frame before dispatching either render core.
static void chargeRow(int y,int a,int b,uint16_t *dst,int step){
  if(boltFrame<0||y<353||y>416)return;
  int t=reverseBolt?108-boltFrame:boltFrame;
  int dy=y-362+int(6*sinf(t*.14f));
  if(dy<0||dy>44)return;
  int l=dy<24?236-dy*3/4:233-(dy-24)/3;
  int r=dy<20?240-dy/3:248-(dy-20)*7/8;
  int fade=min(12,min(t,108-t));
  int k=fade*(dy>44-t*2?5:2);
  uint16_t color=reverseBolt?((k/2)<<11)|((k/2)<<5)|k/3:((k/3)<<11)|(k<<5)|k/2;
  for(int x=max(a,l);x<=min(b,r);x++)dst[(x-a)*step]=color;
}
static void renderRows(int ya, int yb) {
  const Rect &pr = s_phys, &lr = s_log;
  const int w = pr.x1 - pr.x0 + 1;
  for (int ly = ya; ly <= yb; ly++) {
    int px, py; logToPhys(lr.x0, ly, px, py);
    uint16_t *out = fb + (py - pr.y0) * w + (px - pr.x0);
    int step;
    switch (rot & 3) {
      case 0: step = 1; break;
      case 1: step = w; break;
      case 2: step = -1; break;
      default: step = -w; break;
    }
    // Gedrehte Anzeige: Zeile erst mit Schrittweite 1 (schnelle Füllschleifen), dann verteilen.
    // Jeder Kern hat seinen eigenen Zeilenpuffer.
    uint16_t *dst = out;
    int dstStep = step;
    const int n = lr.x1 - lr.x0 + 1;
    uint16_t *tmp = nullptr;
    if (step != 1) { tmp = rowBuf[xPortGetCoreID() & 1]; dst = tmp; dstStep = 1; }
    if (ui::enabled()) ui::renderRow(ly, lr.x0, lr.x1, dst, dstStep);
    else {
      eye.renderRow(ly,lr.x0,lr.x1,dst,dstStep);
      if(boltFrame>=0)chargeRow(ly,lr.x0,lr.x1,dst,dstStep);
      if(ring.filled)ring.overlay(ly,lr.x0,lr.x1,dst,dstStep,CFG.colIris==0xC8C2?0xFAF2:0x65DF);
    }
    if (tmp) for (int k = 0; k < n; ++k, out += step) *out = tmp[k];
  }
}
static void workerTask(void *) {
  for (;;) {
    xSemaphoreTake(s_go, portMAX_DELAY);
    uint32_t start = micros();
    renderRows(s_log.y0, s_workEnd);
    s_bandTime = micros() - start;
    xSemaphoreGive(s_done);
  }
}
static uint32_t s_tRender = 0, s_tPush = 0, s_pixels = 0;   // Messung seit letzter Ausgabe
// Kern 0 zeichnet den nächsten Streifen, während Kern 1 den fertigen
// überträgt. Erst nach Rückkehr von push() wird dessen Speicher frei.
static void drawRect(const Rect &logical) {
  if (logical.empty()) return;
  const Rect area = toPhys(logical);
  const int w = area.x1 - area.x0 + 1;
  const int rows = (BAND_PIXELS / w) & ~1;
  int pendingY = 0, pendingH = 0;
  uint16_t *pending = nullptr;
  auto send = [&]() {
    if (!pending) return;
    uint32_t start = micros();
    disp::push(area.x0, pendingY, w, pendingH, pending);
    s_tPush += micros() - start;
    s_pixels += w * pendingH;
  };
  int index = 0;
  float lastSend = 0.f;
  for (int y = area.y0; y <= area.y1; y += rows) {
    int h = min(rows, area.y1 - y + 1);
    s_phys = {area.x0, (int16_t)y, area.x1, (int16_t)(y+h-1)};
    s_log = toLog(s_phys);
    fb = bands[index];
    if (parallel && w*h>=512) {
      // Beide Kerne zeichnen am selben Streifen: Kern 0 die oberen Zeilen,
      // Kern 1 nach dem Senden die unteren. Der Anteil folgt den gemessenen
      // Zeilenzeiten, damit beide gleichzeitig fertig werden.
      const int n = s_log.y1 - s_log.y0 + 1;
      float km = ((float)n * s_rowW - lastSend) / (s_rowW + s_rowM);
      if (km < 0.f) km = 0.f;
      if (km > (float)n) km = (float)n;
      const int mainRows = (int)(km + .5f);
      const int workRows = n - mainRows;
      s_workEnd = s_log.y0 + workRows - 1;
      xSemaphoreGive(s_go);
      uint32_t t0 = micros();
      send();
      lastSend = (float)(micros() - t0);
      uint32_t t1 = micros();
      if (mainRows > 0) renderRows(s_workEnd + 1, s_log.y1);
      const uint32_t mainTime = micros() - t1;
      xSemaphoreTake(s_done, portMAX_DELAY);
      if (mainRows > 0) s_rowM += ((float)mainTime / mainRows - s_rowM) * .25f;
      if (workRows > 0) s_rowW += ((float)s_bandTime / workRows - s_rowW) * .25f;
      s_bandTime += mainTime;
      index ^= 1;
    } else {
      send();
      uint32_t start = micros();
      renderRows(s_log.y0, s_log.y1);
      s_bandTime = micros() - start;
    }
    s_tRender += s_bandTime;
    pending = fb; pendingY = y; pendingH = h;
  }
  send();
}

static Rect s_prevFull = {0, 0, -1, -1}, s_prevOv[2] = {{0, 0, -1, -1}, {0, 0, -1, -1}}, s_prevZ = {0, 0, -1, -1};
static uint32_t s_kShape = 0, s_kOv = 0, s_kZ = 0;
static bool s_force = true;                  // nach Drehung/Aufwachen: sicher alles neu
// Zeichnet nur, was sich verändert hat. Gibt true zurück, wenn etwas gezeichnet wurde.
// Benachbarte Kacheln bündeln, damit nicht jede Kante einen eigenen
// QSPI-Auftrag benötigt. Alte UND neue Mischkacheln werden gezeichnet.
static void drawChanges(const Eye::Coverage &a, const Eye::Coverage &b) {
  constexpr int N=Eye::GRID, T=Eye::TILE;
  uint32_t rows[N]={};
  for (int y=0; y<N; ++y)
    for (int x=0; x<N; ++x) {
      uint8_t c=b.cells[y][x];
      if (!c || a.cells[y][x]!=c) rows[y] |= 1u<<x;
    }
  for (int y=0; y<N; ++y) while (rows[y]) {
    int x=__builtin_ctz(rows[y]), end=x+1;
    while (end<N && (rows[y] & (1u<<end))) ++end;
    uint32_t mask=(1u<<end)-(1u<<x);
    int bottom=y;
    do { rows[bottom++] &= ~mask; }
    while (bottom<N && (rows[bottom]&mask)==mask);
    drawRect({(int16_t)(x*T),(int16_t)(y*T),
              (int16_t)min(465,end*T-1),(int16_t)min(465,bottom*T-1)});
  }
}
static bool drawFrame() {
  int nextBolt=boltStart?int((millis()-boltStart)/20):-1;
  if(nextBolt>108){nextBolt=-1;boltStart=0;}
  bool pulse=nextBolt!=boltFrame;
  boltFrame=nextBolt;
  uint32_t kShape = eye.shapeKey(), kOv = eye.overlayKey(), kZ = eye.zKey();
  if (!s_force && kShape == s_kShape && kOv == s_kOv) {
    if(pulse)drawRect({216,352,251,417});
    if(kZ==s_kZ)return pulse;
    // Moving Zs leave the prepared eye geometry and closed lids unchanged.
    eye.prepareZ();
    Rect z=eye.zRect();
    drawRect(unite(z,s_prevZ));
    s_prevFull=unite(s_prevFull,z);s_prevZ=z;s_kZ=kZ;
    return true;
  }
  eye.prepare();
  Rect ov[2] = {eye.overlayRect(0), eye.overlayRect(1)}, z = eye.zRect();
  bool drew = false;
  static uint32_t oldOutline;
  uint32_t outline = eye.outlineKey();
  static Rect oldTop, oldBottom, oldCore[2];
  static bool hadBands = false;
  static Mood prevMood = Mood::AWAKE;
  Rect top = {}, bottom = {}, core[] = {eye.solidCore(0), eye.solidCore(1)};
  bool hasBands = eye.lidBands(top, bottom);
  static Eye::Coverage maps[2];
  static int current=0;
  static bool hadMap=false;
  // Beim Schütteln bewegen sich beide Augen. Zusammenhängende Streifen
  // erlauben paralleles Senden statt vieler kleiner Kachelaufträge.
  bool mapped=eye.mood()!=Mood::SHAKE && eye.classify(maps[current]);
  if (!s_force && mapped && hadMap && outline!=oldOutline) {
    drawChanges(maps[current^1],maps[current]);
    s_prevFull=eye.contentRect();
    drew=true;
  } else if (!s_force && kShape != s_kShape && outline == oldOutline && hasBands && hadBands && prevMood == eye.mood()) {
    Rect bounds = eye.contentRect();
    auto sweep = [&](Rect a, Rect b) {
      Rect dirty = unite(a,b);
      dirty.y0 = max(dirty.y0, bounds.y0);
      dirty.y1 = min(dirty.y1, bounds.y1);
      if (!dirty.empty()) { drawRect(dirty); drew = true; }
    };
    sweep(top, oldTop);
    sweep(bottom, oldBottom);
    if (kOv != s_kOv) {
      for (int e = 0; e < 2; ++e) drawRect(unite(ov[e], s_prevOv[e]));
      drew = true;
    }
  } else if (s_force || kShape != s_kShape) {
    // Lider/Stimmung geändert: ganzes Bild (plus altes Gebiet, damit keine Reste bleiben)
    Rect now = unite(eye.contentRect(), z);
    drawRect(unite(now, s_prevFull));
    s_prevFull = now;
    drew = true;
  } else {
    if (kOv != s_kOv) {                      // nur Blick/Pupille/Herz/Spirale
      for (int e = 0; e < 2; ++e) {
        Rect box = unite(ov[e],s_prevOv[e]);
        // Unveränderten Kern aussparen. Auf gerade Grenzen nach innen runden.
        int16_t l = (max(core[e].x0,oldCore[e].x0)+1)&~1;
        int16_t r = (min(core[e].x1,oldCore[e].x1)+1)&~1;
        int16_t t = (max(core[e].y0,oldCore[e].y0)+1)&~1;
        int16_t b = (min(core[e].y1,oldCore[e].y1)+1)&~1;
        if (l < box.x0 || t < box.y0 || r > box.x1 || b > box.y1 ||
            r-l < 40 || b-t < 40) { drawRect(box); continue; }
        drawRect({box.x0,box.y0,box.x1,(int16_t)(t-1)});
        drawRect({box.x0,b,box.x1,box.y1});
        drawRect({box.x0,t,(int16_t)(l-1),(int16_t)(b-1)});
        drawRect({r,t,box.x1,(int16_t)(b-1)});
      }
      drew = true;
    }
    if (kZ != s_kZ) {                        // nur die Schlaf-Zs
      drawRect(unite(z, s_prevZ));
      s_prevFull = unite(s_prevFull, z);
      drew = true;
    }
  }
  if(pulse){drawRect({216,352,251,417});drew=true;}
  current ^= 1; hadMap=mapped;
  oldOutline = outline;
  oldCore[0] = core[0]; oldCore[1] = core[1];
  oldTop = top; oldBottom = bottom; hadBands = hasBands; prevMood = eye.mood();
  s_prevOv[0] = ov[0]; s_prevOv[1] = ov[1]; s_prevZ = z;
  s_kShape = kShape; s_kOv = kOv; s_kZ = kZ; s_force = false;
  return drew;
}

// ---------- Eingaben ----------
static void resetFace() {
  s_prevFull = {0,0,-1,-1};
  s_force = true;
  disp::fill(0);
}
static void cancelRing() {
  if(!ring.filled)return;
  ring.filled=0;
  s_prevFull={0,0,465,465};s_force=true;
}
static unsigned originalColor;
static void openMenu() {
  cancelRing();
  if (ui::menu() || !bands[0] || !ui::enter()) return;
  body=Body{};
  originalColor=ui::settings.color;
  unsigned fav=eye.memory.favorite();
  ui::favorite(eye.memory.colors[fav]?fav:5);
  eye.setTilt(false,0,0);
  eye.poke();
  disp::sleep(false);
  disp::setBrightness(CFG.brightness);
  resetFace();
}
// Reverse the procedural intro. Use the same clock as startup.
static void farewell() {
  if(!ui::beginBoot(esp_random()%4))return;
  const uint32_t start=millis();
  bool first=true;
  for(;;){
    const uint32_t progress=millis()-start;
    if(progress>=BootIntro::Duration)break;
    Rect area;
    if(!ui::bootFrame(BootIntro::Duration-1-progress,area))break;
    if(first){area=unite(area,Rect{73,73,392,392});first=false;}
    if(!area.empty())drawRect(area);
    delay(1);
  }
  ui::endBoot();
}
// Commit the request before restarting. Only erase after the cloud worker
// has stopped, with the marker in the namespace cleared last.
static bool prepareStar(bool &welcome){
  Preferences local,remote;
  if(!local.begin("starheart",false))return false;
  if(local.getBool("wipe",false)){
    if(!remote.begin("starcloud",false)||!remote.clear())return false;
    remote.end();
    if(!local.clear())return false;
  }
  // Existing stars retain their ordinary startup after a firmware upgrade.
  welcome=!local.getBool("greeted",false)&&!local.isKey("bond")&&
          !local.isKey("settings")&&!local.isKey("upright")&&!local.isKey("energy");
  if(welcome&&remote.begin("starcloud",true)){
    welcome=!remote.isKey("login");
    remote.end();
  }
  giftPending=local.getBool("gift",false);
  holidayReplay=local.getBool("xmas",false);
  welcome=welcome||giftPending;
  local.end();
  return true;
}
static void applyMenu(bool exit) {
  ui::apply(CFG); eye.configure(CFG);
  disp::setBrightness(CFG.brightness);
  if (exit) {
    auto request=ui::takeRequest();
    if(request==ui::Request::Gift){
      Preferences p;
      if(!p.begin("starheart",false)||!p.putBool("gift",true)){
        ui::resetFailed();return;
      }
      p.end();
    }
    if(request==ui::Request::Reset){
      Preferences p;
      if(!p.begin("starheart",false)||!p.putBool("wipe",true)){
        Serial.println("Reset not saved");ui::resetFailed();return;
      }
      p.end();
      motor::stop();
      ui::paintMenu();drawRect({73,73,392,392});
      // A stale entry can be removed from My stars if we are offline.
      if(cloud::screen().linked&&WiFi.status()==WL_CONNECTED){
        cloud::send(cloud::Forget);
        uint32_t t=millis();
        while(cloud::screen().linked&&millis()-t<9000)delay(40);
      }
      delay(500);
      ESP.restart();return;
    }
    if(originalColor!=ui::settings.color)eye.memory.count(eye.memory.colors,5,ui::settings.color);
    ui::leave();
    if(request!=ui::Request::None){
      remember(false,true);
      standbyMode=request==ui::Request::Off||request==ui::Request::Gift;
      if(standbyMode){motor::stop();farewell();}
      disp::setBrightness(0);disp::sleep(true);
      if(standbyMode){
        wakeHold=WakeHold{};cableWake=CableWake{};
        imu::standby();
      }
      pocket=true;return;
    }
    eye.pack=ui::imported;
    eye.poke();
    resetFace();
  }
}
static void menuAction(ui::Action action) {
  if(ui::menu()) applyMenu(ui::action(action));
}
static void handleButton() {
  static bool raw=false, down=false;
  static uint32_t changed=0, pressed=0;
  bool r=digitalRead(PIN_BOOT)==LOW;
  uint32_t now=millis();
  if (r!=raw) { raw=r; changed=now; }
  if (raw==down || now-changed<25) return;
  down=raw;
  if (down) { pressed=now; return; }
  bool hold=now-pressed>=650;
  if(pocket){
    if(hold){pocket=false;disp::sleep(false);disp::setBrightness(CFG.brightness);eye.poke();resetFace();}
    return;
  }
  if (ui::menu()) menuAction(hold?ui::Action::Select:ui::Action::Next);
  else if (hold) openMenu();
  else eye.poke();
}
static bool touching=false;
static void handleTouch() {
  static bool down = false, dragged = false, wasAsleep = false, menuDown = false;
  static int16_t sx, sy, startY, endY, lastX;
  static uint32_t t0, lastTap;
  static int travel,turns,anchor,dir;
  static Trace trace;
  int16_t x, y;
  touch::State state = touch::read(x,y);
  touching=state==touch::State::Down;
  if(!touching||ui::menu())cancelRing();
  if (ui::menu()) {
    // Ignore a finger that was already touching the face when the menu opened.
    if (down) {
      if (state!=touch::State::Down) down=dragged=false;
      menuDown=false;
      return;
    }
    static int fromX,fromY,toX,toY;
    if(state==touch::State::Error) menuDown=false;
    else if(state==touch::State::Down) {
      physToLog(x,y,toX,toY);
      if(!menuDown) { fromX=toX;fromY=toY;menuDown=true; }
    } else if(menuDown) {
      menuDown=false;
      applyMenu(ui::gesture(fromX,fromY,toX,toY));
    }
    return;
  }
  menuDown=false;
  if (state == touch::State::Error) {
    if (down && dragged) eye.setTilt(false,0,0);
    down = dragged = false; lastTap = 0;
    return;
  }
  if (state == touch::State::Down) {
    int lx, ly; physToLog(x, y, lx, ly);
    if (!down) {
      trace=Trace{};eye.contact();
      down = true; dragged = false; sx = x; sy = y; t0 = millis();
      startY = endY = ly; lastX = anchor = lx; travel = turns = dir = 0;
      wasAsleep = eye.mood() == Mood::SLEEP;   // aus dem Schlaf: erst nur aufwachen
      eye.poke();
    }
    trace.point(lx,ly);
    int stepX=abs(lx-lastX);
    endY=ly;travel+=stepX;lastX=lx;
    if(abs(lx-anchor)>42) {
      int side=lx>anchor?1:-1;
      if(dir && side!=dir)++turns;
      dir=side;anchor=lx;
    }
    if (abs(x - sx) + abs(y - sy) > 16) dragged = true;
    if(!dragged && !wasAsleep && bands[0]) {
      unsigned progress=HoldRing::progress(millis()-t0);
      if(progress>ring.filled)drawRect(ring.advance(progress));
      if(progress==HoldRing::Steps){lastTap=0;openMenu();return;}
    }
    if(dragged)cancelRing();
    if (dragged) {                           // Finger ziehen: Auge schaut hinterher
      float gx = (lx - 233) / 170.0f, gy = (ly - 233) / 170.0f, m = sqrtf(gx * gx + gy * gy);
      if (m > 1) { gx /= m; gy /= m; }
      if (eye.mood() == Mood::AWAKE) eye.cancelMotion();
      if(turns && millis()-t0>180 && stepX>=3) eye.stroke(stepX*ui::gain(2));
      eye.setTilt(true, gx, gy);
      eye.poke();
    }
  } else if (down) {
    down = false;
    eye.setTilt(false, 0, 0);
    if (wasAsleep) return;
    uint32_t now = millis(), held = now-t0;
    if(dragged&&trace.circle()){eye.circle(trace.winding>0?1:-1);lastTap=0;}
    else if ((!dragged && held >= HoldRing::Hold) || (startY<66 && endY-startY>105)) { lastTap=0; openMenu(); }
    else if (!dragged && held >= 700) eye.respond(Cue::Hold);
    else if (!dragged) {
      if (lastTap && now-lastTap < 380) { eye.respond(Cue::Double); lastTap = 0; }
      else { eye.pokeSide(abs(lastX-233)>33&&abs(startY-230)<116?(lastX<233?-1:1):0); lastTap = now; }
    } else if (turns && travel>135 && held>260) eye.petEnd(trace.side(),1000.f*trace.length/held);
    else if (held < 650 && endY-startY > 155) eye.respond(Cue::Down);
    else if (held < 650 && startY-endY > 155) eye.respond(Cue::Up);
    else if (held < 450 && travel > 195) eye.respond(Cue::Across);
  }
}

static float g_ax, g_ay, g_az;                // letzte Messung (für "i")
static Jolts jolts;
static Handling handling;
static unsigned shakeCount = 0;
static int heapTestAddr = 0;
static float maxJerk = 0;
static void mapAxes(float &ax,float &ay){
#if IMU_SWAP_XY
  { float t = ax; ax = ay; ay = t; }
#endif
#if IMU_FLIP_X
  ax = -ax;
#endif
#if IMU_FLIP_Y
  ay = -ay;
#endif
}
static void handleImu(float dt) {
  static WakeMotion wake;
  static float lull=0;
  static bool init = false;
  static float fx, fy, fz, rx, ry, rz;      // fx = schnell geglättet, rx = Ruhelage (langsam)
  float ax, ay, az;
  static bool tilting = false;
  if (touching || !imu::read(ax, ay, az)) {
    eye.gravity(0,0);
    handling=Handling{};
    if (tilting && !touching) eye.setTilt(false,0,0);
    wake=WakeMotion{};body=Body{};lull=0;
    tilting = init = false;
    jolts = Jolts{};
    return;
  }
  mapAxes(ax,ay);
  g_ax = ax; g_ay = ay; g_az = az;
  if (!init) { fx = rx = ax; fy = ry = ay; fz = rz = az; init = true; }

  // Ruck = Abweichung von der geglätteten Lage
  float jx = ax - fx, jy = ay - fy, jz = az - fz, jerk = sqrtf(jx * jx + jy * jy + jz * jz);
  float kf = 1 - expf(-dt * 12), kr = 1 - expf(-dt * 0.35f);
  fx += (ax - fx) * kf; fy += (ay - fy) * kf; fz += (az - fz) * kf;
  rx += (fx - rx) * kr; ry += (fy - ry) * kr; rz += (fz - rz) * kr;

  uint32_t now = millis();
  auto event=body.sample(dt,FlatGuide::normalized(ui::settings.reserved,fz),jerk,imu::rotation(),ui::rocking());
  if(event==Body::Hide){eye.setTilt(false,0,0);eye.hide();jolts=Jolts{};return;}
  if(event==Body::Reveal){eye.poke();eye.react(Motion::Peek);return;}
  if(body.hidden)return;
  if(event==Body::Whirl){eye.contact();eye.dizzy();jolts=Jolts{};return;}
  if(event==Body::Rock&&eye.mood()==Mood::AWAKE){eye.forceSleepy();lull=10;}
  if(lull>0&&jerk<.32f&&fabsf(imu::rotation())<95){lull-=dt;return;}
  lull=0;
  if(eye.mood()==Mood::SLEEP&&jerk>.065f&&jerk<.16f)eye.stir();
  if(eye.mood()==Mood::SLEEP||eye.mood()==Mood::SLEEPY){
    float dx=fx-rx,dy=fy-ry,dz=fz-rz;
    if(wake.sample(dt,jerk/(1+.65f*eye.depth()),sqrtf(dx*dx+dy*dy+dz*dz))){eye.contact();eye.poke();}
  }else wake=WakeMotion{};
  if(orientation.sample(fx,fy,fz,dt,jerk)) {
    jolts=Jolts{};
    eye.respond(Cue::Flip);
  }
  if(saveUpright && orientation.ready) storeUpright();
  if(orientation.flipped) {
    eye.gravity(0,0);
    eye.hanging();eye.setTilt(true,0,-1);tilting=true;
    return;
  }
  // Use sustained gravity in the calibrated screen plane, separately
  // from the existing transient tilt gesture. Suppress walking impulses.
  if(orientation.ready&&handling.wear<=0&&!jolts.busy()&&jerk<.32f){
    float side=(handed?handed:1)*(orientation.uy*fx-orientation.ux*fy);
    float down=orientation.ux*fx+orientation.uy*fy;
    eye.gravity(fminf(1,fmaxf(-1,side)),fminf(1,fmaxf(-1,down)));
  }else eye.gravity(0,0);
  float vertical=orientation.ready?-(orientation.ux*fx+orientation.uy*fy):0;
  float gain=ui::gain(0);
  Cue detected=handling.update(dt,vertical,fz,jerk,jx*gain,jy*gain);
  if(detected==Cue::Lift||detected==Cue::Gentle)eye.contact();
  if(detected!=Cue::Count)eye.respond(detected);
  if (jerk > maxJerk) maxJerk = jerk;
  unsigned n = jolts.update(now,jerk*gain,eye.mood()==Mood::SHAKE,jx*gain,jy*gain,jz*gain,handling.wear>0);
  if (n == 3) {
    ++shakeCount;
    eye.shake((jolts.strength()-.9f)/2.1f);
  }
  else if (eye.mood()==Mood::SHAKE && jerk>.74f)
    eye.driveShake((jerk-.74f)/2.26f);
  else if (n && eye.mood() == Mood::AWAKE)
    eye.respond(Cue::Gentle);
  if(ui::energy.wear&&handling.wear>0&&!jolts.busy()&&!touching&&eye.mood()==Mood::AWAKE){
    eye.setTilt(true,.42f*sinf(now*.004f),.16f*cosf(now*.008f));tilting=true;return;
  }
  if (jolts.busy() || handling.wear>0) {
    if (tilting && !touching) eye.setTilt(false,0,0);
    tilting = false;
    return;
  }


  // Neigung gegenüber der Ruhelage -> Blick (kehrt nach ein paar Sekunden zur Mitte zurück)
  float vx = (fx - rx) / 0.35f, vy = (fy - ry) / 0.35f, lx, ly;
  if(handed && orientation.ready){
    lx=handed*(orientation.uy*vx-orientation.ux*vy);
    ly=orientation.ux*vx+orientation.uy*vy;
  } else switch (rot & 3) {                         // Sensor dreht mit dem Board mit
    case 0: lx = vx; ly = vy; break;
    case 1: lx = vy; ly = -vx; break;
    case 2: lx = -vx; ly = -vy; break;
    default: lx = -vy; ly = vx; break;
  }
  // Gaze follows measured tilt. Single-target range has no azimuth.
  if(ui::radar.nearby&&!ui::worn){lx*=1.35f;ly*=1.15f;}
  float m = sqrtf(lx * lx + ly * ly);
  if (m > 0.35f) { if (m > 1) { lx /= m; ly /= m; } eye.setTilt(true, lx, ly); tilting = true; }
  else if (tilting) { eye.setTilt(false, 0, 0); tilting = false; }
}

static bool testing = false;
static uint32_t testStart, testFrames, testSlow;
static void handleSerial() {
  static char last = 0;
  while (Serial.available()) {
    char c = Serial.read();
    static char stamp[13];static int digits=-1;
    if(c=='T'){digits=0;continue;}
    if(digits>=0){
      if(c<'0'||c>'9'){digits=-1;continue;}
      stamp[digits++]=c;
      if(digits==12){
        digits=-1;Calendar v;
        if(sscanf(stamp,"%4d%2d%2d%2d%2d",&v.year,&v.month,&v.day,&v.hour,&v.minute)==5&&localClock::set(v)){
          networkClock=false;refreshClock();Serial.println("RTC written");
        }else Serial.println("RTC error");
      }
      continue;
    }
    if (c=='m') { if(ui::menu()) menuAction(ui::Action::Back); else openMenu(); }
    else if(ui::menu()) { if(c=='n') menuAction(ui::Action::Next); else if(c=='+') menuAction(ui::Action::Select); }
    else if (last == 'r' && c >= '0' && c <= '3') {
      rot = c - '0'; disp::fill(0); s_prevFull = {0, 0, -1, -1}; s_force = true;
      Serial.printf("Drehung = %d (in board.h als SCREEN_ROTATION eintragen)\n", rot);
    } else if (c >= 'A' && c <= 'L') eye.react((Motion)(c-'A'));
    else if (c == 'b') {
      testing = true; testStart = millis(); testFrames = testSlow = 0;
      eye.react(Motion::Count);
    }
    else if(c=='P')eye.playPack();
    else if(c=='O')eye.circle(1);
    else if(c=='R')eye.react(Motion::Sneeze);
    else if(c=='Y')eye.react(Motion::Yoohoo);
    else if(c=='N')eye.visit(true);
    else if(c=='Q')eye.visit(false);
    else if (c == 't') eye.respond(Cue::Poke);
    else if (c == 'p') eye.respond(Cue::Pet);
    else if (c == 'g') eye.respond(Cue::Gentle);
    else if (c == 'k') { orientation=Orientation{};saveUpright=true;eye.setTilt(false,0,0);Serial.println("Hold upright to calibrate"); }
    else if (c == 'u') eye.respond(Cue::Flip);
    else if (c == 'l') eye.respond(Cue::Lift);
    else if (c == 'c') {eye.power(true,false);reverseBolt=false;boltStart=millis();}
    else if (c == 'v') eye.power(false,true);
    else if (c == 'x') eye.power(false,false);
    else if (c == 's') eye.shake();
    else if (c == 'y') {
      // Messung: nur dieser Kern zeichnet den Augenbereich, ohne Senden. Zeigt, ob das
      // Zeichnen selbst langsam ist (PSRAM/Cache) oder nur durch andere Tasks gebremst wird.
      Rect r = eye.contentRect();
      if (r.empty() || !bands[0]) { Serial.println("Kein Bereich"); }
      else {
        eye.prepare();
        const int w = r.x1 - r.x0 + 1;
        uint32_t best = 0xFFFFFFFF;
        for (int pass = 0; pass < 5; ++pass) {
          uint32_t t = micros();
          for (int y = r.y0; y <= r.y1; ++y) eye.renderRow(y, r.x0, r.x1, bands[0], 1);
          t = micros() - t;
          if (t < best) best = t;
        }
        Serial.printf("Zeichentest: %u us fuer %d x %d Pixel = %u ns/Pixel | intern frei %u kB, PSRAM frei %u kB\n",
                      (unsigned)best, w, r.y1 - r.y0 + 1, (unsigned)(best * 1000ull / ((uint32_t)w * (r.y1 - r.y0 + 1))),
                      (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024), (unsigned)(ESP.getFreePsram() / 1024));
        { char dbg[420]; eye.debugState(dbg, sizeof dbg); Serial.println(dbg); }
        // Rohdaten: Takt, Speicherorte und einfache Schleifen. 0x3C.. = PSRAM, 0x3FC.. = interner RAM.
        Serial.printf("CPU %u MHz | Flash %u MHz | Eye@%p Band@%p Heap-Test@%p\n",
                      (unsigned)ESP.getCpuFreqMHz(), (unsigned)(ESP.getFlashChipSpeed() / 1000000),
                      (void *)&eye, (void *)bands[0], (void *)&heapTestAddr);
        {
          volatile float f = 1.0001f; uint32_t t = micros();
          for (int i = 0; i < 200000; ++i) f = f * 1.0000001f + 0.5f;
          t = micros() - t;
          Serial.printf("Float: %u ns pro Rechenschritt\n", (unsigned)(t * 1000ull / 200000));
          volatile uint32_t sum = 0;
          uint16_t *dma = bands[0];
          t = micros();
          for (int rep = 0; rep < 20; ++rep) for (int i = 0; i < 8192; ++i) dma[i] = (uint16_t)i;
          t = micros() - t;
          Serial.printf("Schreiben intern: %u ns pro Pixel\n", (unsigned)(t * 1000ull / (20 * 8192)));
          uint16_t *ps = (uint16_t *)heap_caps_malloc(8192 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
          if (ps) {
            t = micros();
            for (int rep = 0; rep < 20; ++rep) for (int i = 0; i < 8192; ++i) sum += ps[i];
            t = micros() - t;
            Serial.printf("Lesen PSRAM: %u ns pro Wert\n", (unsigned)(t * 1000ull / (20 * 8192)));
            free(ps);
          }
        }
      }
    }
    else if (c == 'd') eye.dizzy();
    else if (c == 'j') eye.dreamNow();
    else if (c == 'z') eye.forceSleepy();
    else if (c == 'i') {
      sensors::report();
      Serial.printf("Radar frames %u age %u ms raw %d cm filtered %d cm trend %d\n",ui::radar.packets,unsigned(millis()-ui::radar.last),ui::radar.raw,ui::radar.cm,ui::radar.trend);
      Serial.printf("OT1 %d distance %d cm visits %u cell %d mV estimate %d%% wear %d\n",ui::radar.valid,ui::radar.cm,ui::radar.visits,ui::cell.mv,ui::cell.percent,ui::worn);
      auto &d=eye.clock;
      Serial.printf("Clock %04d-%02d-%02d %02d:%02d | bond %.2f side %.2f | gyro %.1f dps\n",d.year,d.month,d.day,d.hour,d.minute,eye.memory.bond,eye.memory.side,imu::rotation());
      Serial.printf("Upright ready=%d axis %.2f %.2f\n",orientation.ready,orientation.ux,orientation.uy);
      auto &p=eye.personality;
      Serial.printf("trust %.2f energy %.2f curiosity %.2f irritation %.2f wear %.1f inverted %d\n",
        p.trust,p.energy,p.curiosity,p.irritation,handling.wear,orientation.flipped);
      Serial.printf("Shakes=%u | hits=%u | %s | peak=%.2f g\n",shakeCount,jolts.hits(),
                    jolts.blocked()?"busy":"ready",maxJerk);
      maxJerk=0;
      Serial.printf("IMU ax=%.2f ay=%.2f az=%.2f g | Stimmung: %s\n", g_ax, g_ay, g_az, moodName(eye.mood()));
    }
    last = c;
  }
}

// ---------- Start ----------
static bool radarPort=false;
static void startRadar(){
  uart_config_t cfg{};
  cfg.baud_rate=115200;cfg.data_bits=UART_DATA_8_BITS;cfg.stop_bits=UART_STOP_BITS_1;
  cfg.parity=UART_PARITY_DISABLE;cfg.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;cfg.source_clk=UART_SCLK_DEFAULT;
  radarPort=uart_param_config(UART_NUM_1,&cfg)==ESP_OK&&
    uart_set_pin(UART_NUM_1,UART_PIN_NO_CHANGE,STAR_RADAR_RX,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE)==ESP_OK&&
    uart_driver_install(UART_NUM_1,1024,0,0,nullptr,0)==ESP_OK;
}
static bool ecoNow(){
  if(onCable())return false;
  return ui::energy.mode==1||ui::cell.low||
    (ui::energy.mode==0&&(ui::worn||eye.mood()==Mood::SLEEP||
     (ui::radar.valid&&!ui::radar.nearby&&millis()-ui::radar.away>45000)));
}
static int batteryMv(){
  int sum=0;
  for(int i=0;i<8;i++)sum+=analogReadMilliVolts(STAR_CELL_ADC);
  int pin=sum/8;
  return pin<1500?pin*3:pin*3/2;
}
static void pollRadar(uint32_t now){
  auto &r=ui::radar;
  auto &o=ui::energy;
  if(radarPort){
    uint8_t bytes[96];
    int n=uart_read_bytes(UART_NUM_1,bytes,sizeof bytes,0);
    if(o.range)for(int i=0;i<n;++i)r.feed(bytes[i],now,o);
  }
  r.expire(now);
}
// While the display is white only the centre canvas is sent. No idle
// reactions or sleep timers run until the checks finish.
static void startupChecks(){
  uint32_t started=millis(),adc=started-250,paint=started-100;
  uint32_t stable=0;
  bool released=false,dimmed=false,rendered=false;
  int pressed=0;
  WakeHold key;
  ui::Startup s;
  cloud::tick(int(eye.mood()),eye.memory.bond,eye.personality.energy,
              eye.personality.curiosity,CFG.colIris,CFG.colWhite,false,ecoNow());
  for(;;){
    uint32_t now=millis(),age=now-started;
    pollHost(now);
    if(cloud::takeTimeSync())refreshClock(true);
    sensors::service();
    pollRadar(now);
    if(ui::energy.cell&&now-adc>=250){
      adc=now;ui::cell.sample(batteryMv(),now);
    }
    float ax,ay,az;
    s.motion=imu::read(ax,ay,az)&&ax*ax+ay*ay+az*az>.01f;
    int16_t px=0,py=0;
    auto touchState=touch::read(px,py);
    s.touch=touchState!=touch::State::Error&&sensors::ready(I2C_TOUCH);
    s.battery=!ui::energy.cell||ui::cell.percent>=0;
    s.radar=!ui::energy.range||(ui::radar.valid&&ui::radar.packets>=2&&now-ui::radar.last<3000);
    if(!s.ready())stable=0;
    else if(!stable)stable=now;
    if(stable&&now-stable>=420&&age>=1700)break;
    if(age>=5000&&!s.ready()){
      if(key.update(digitalRead(PIN_BOOT)==LOW,now)||(Serial.available()&&Serial.read()=='s'))break;
      if(touchState==touch::State::Down&&released){
        int x,y;physToLog(px,py,x,y);
        x-=73;y-=73;
        pressed=y>=263&&y<=311?(x>=13&&x<153?1:x>=167&&x<307?2:0):0;
      }else if(touchState==touch::State::Up){
        released=true;
        if(pressed==2)break;
        if(pressed==1){
          started=now;released=false;ui::radar=RadarSense{};ui::cell=CellSense{};
          if(!radarPort&&ui::energy.range)startRadar();
        }
        pressed=0;
      }else pressed=0;
    }else {released=false;pressed=0;}
    bool dim=age>20000;
    if(dim!=dimmed){dimmed=dim;disp::setBrightness(dim?12:min(95,int(CFG.brightness)));}
    if(now-paint>=(dim?400u:65u)){
      paint=now;
      rendered=ui::paintStartup(s,age);
      if(rendered)drawRect({73,73,392,392});
      else {Serial.println("Check screen unavailable, s to skip");delay(150);}
    }
    delay(24);
  }
  ui::endStartup();
  int level=dimmed?12:min(95,int(CFG.brightness));
  for(int i=15;i>=0;i--){disp::setBrightness(level*i*i/225);delay(14);}
  disp::fill(0);
  disp::setBrightness(CFG.brightness);
}
static void senseHardware(uint32_t now){
  static uint32_t poll=0,adc=0,refresh=0,moving=0,lastHello=0,lastPlay=0,lastApproach=0;
  static bool walking=false,previous=false,wasCharging=false,wasLow=false;
  static unsigned greeted=0;
  if(now-poll<20)return;
  poll=now;
  auto &r=ui::radar;
  auto &c=ui::cell;
  auto &o=ui::energy;
  pollRadar(now);
  if(!pocket&&!ui::menu()&&handling.wear>0)moving=now;
  ui::worn=o.wear&&moving&&now-moving<5000;
  bool active=!pocket&&!ui::menu()&&!touching&&!body.hidden&&!orientation.flipped;
  bool here=r.nearby&&!ui::worn&&!pocket;
  if(ui::worn&&!walking&&active&&eye.settled())eye.react(Motion::Dangle);
  walking=ui::worn;
  if(r.visits!=greeted){
    greeted=r.visits;lastPlay=now;
    if(here&&active&&
       (eye.hiding()||!lastHello||now-lastHello>18000||(now-lastHello>8500&&now-r.away<9000))){
      if(eye.mood()==Mood::SLEEP||eye.mood()==Mood::SLEEPY)eye.poke();
      if(eye.mood()==Mood::AWAKE)eye.returnHome(r.away?(now-r.away)/1000:30);
      lastHello=now;
    }
  }
  // Only begin a waiting game on a confirmed departure, never on a
  // missing UART frame, pocket mode or walking past somebody.
  if(previous&&!here&&r.valid&&!r.session&&r.away&&now-r.away<500&&
     active&&!ui::worn&&!c.low&&eye.settled()&&r.visits%3==1)eye.react(Motion::Hide);
  if(here!=previous){
    if(here&&active&&eye.hiding())eye.returnHome(0);
    eye.presence(here);
    previous=here;
  }
  if(active&&here&&r.cm>0&&now-r.last<3000){
    if(eye.settled()&&r.trend==1&&now-r.changed<1200&&now-lastApproach>12000){
      eye.react(r.cm<55?Motion::Shy:Motion::Wonder);
      lastApproach=now;
    }else if(eye.settled()&&now-lastPlay>90000){
      eye.react((esp_random()&1)?Motion::Yoohoo:Motion::SideEye);lastPlay=now;
    }
  }
  if(o.cell&&now-adc>=250){
    adc=now;
    c.sample(batteryMv(),now);
  }

  pollHost(now);
  bool power=onCable();
  if(!power&&(!o.cell||!c.mv)&&!wasCharging){
    wasLow=wasCharging=false;
    eye.personality.charging=eye.personality.low=false;
  }else if(active&&(wasCharging!=power||wasLow!=c.low)){
    if(wasCharging&&!power&&!c.low&&(!o.cell||c.mv)){
      eye.unplug();boltStart=now;reverseBolt=true;
    }
    eye.power(power,c.low);
    if(power&&!wasCharging){boltStart=now;reverseBolt=false;}
    wasCharging=power;wasLow=c.low;
  }
  if(now-refresh>=500){refresh=now;ui::refreshEnergy();}
}
void setup() {
  if(esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT0)rtc_gpio_deinit((gpio_num_t)PIN_BOOT);
  Serial.begin(115200);
  delay(300);
  Serial.println("\n*** Starheart startet ***");
  eyeSeed(esp_random());

  if (!disp::begin()){Serial.println("FEHLER: Display startet nicht");delay(2000);ESP.restart();return;}
  Serial.printf("Display-Treiber: %s (ID 0x%02X)\n", disp::panelName(), disp::panelId());
  bool welcome=false;
  while(!prepareStar(welcome)){
    Serial.println("Storage unavailable, retrying in 2s");
    delay(2000);
  }
  disp::setBrightness(55);disp::fill(0xffff);
  startRadar();
  ui::init();remember(true);eye.restore();eye.pack=ui::imported;
  ui::apply(CFG); eye.configure(CFG);
  disp::setBrightness(min(95,int(CFG.brightness)));
  pinMode(PIN_BOOT,INPUT_PULLUP);

  for (auto &band : bands)
    band = (uint16_t *)heap_caps_malloc(BAND_PIXELS * sizeof(uint16_t),
                                        MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
  if (!bands[0]) bands[0] = (uint16_t *)malloc(BAND_PIXELS * sizeof(uint16_t));
  if (!bands[0]) { Serial.println("Kein Renderpuffer"); return; }
  s_go = xSemaphoreCreateBinary();
  s_done = xSemaphoreCreateBinary();
  parallel = bands[1] && s_go && s_done &&
      xTaskCreatePinnedToCore(workerTask, "render", 4096, nullptr, 5, nullptr, 0) == pdPASS;
  Serial.printf("Streifenpuffer: %s, Drehung r%d\n", parallel ? "parallel" : "einfach", rot);
  cloud::begin();ui::apply(CFG);eye.configure(CFG);
  loadUpright();
  sensors::begin();refreshClock();
  motor::begin();
  Serial.printf("Touch: %s | Bewegungssensor: %s | PSRAM frei: %u kB\n",
                sensors::ready(I2C_TOUCH) ? "ok" : "FEHLT", sensors::ready(I2C_IMU) ? "ok" : "FEHLT", (unsigned)(ESP.getFreePsram() / 1024));

  uint32_t tSpr = millis();
  bool spr = eye.buildSprites();
  Serial.printf("Teile vorberechnet: %s (%lu ms)\n", spr ? "ok" : "FEHLER, langsamer Modus", millis() - tSpr);
  bool cableBoot=restartToken==cableToken;
  restartToken=0;
  startupChecks();
  if(cableBoot&&ui::cell.mv)ui::cell.cableStart(millis());
  welcome=welcome||(holidayReplay&&starTime::christmas(eye.clock));
  bool seamless=false;
  if (ui::beginBoot(esp_random()%4,welcome)) {
    seamless=ui::builtInBoot();
    uint32_t t=millis(); Rect area;
    uint32_t lastSample=t;
    while (ui::bootFrame(millis()-t,area)) {
      // Learn upright during the intro, before the first turn.
      if(!orientation.ready && millis()-lastSample>=25){
        lastSample=millis();
        float x,y,z;
        if(imu::read(x,y,z)){
          mapAxes(x,y);
          orientation.sample(x,y,z,.025f,0);
        } else orientation.stable=0;
      }
      if (!area.empty()) drawRect(area);
      delay(1);
    }
    ui::endBoot();
    if(welcome){
      Preferences p;
      if(p.begin("starheart",false)){
        if(p.putBool("greeted",true)&&giftPending){
          // Save replay before consuming the one-shot gift. A power cut
          // anywhere in the intro leaves at least one of the flags set.
          if(starTime::christmas(eye.clock))holidayReplay=p.putBool("xmas",true)>0;
          if(holidayReplay||!starTime::christmas(eye.clock))p.remove("gift");
        }
        p.end();
      }
    }
  }
  if (!seamless) disp::fill(0);
  else s_prevFull={25,100,440,355};
  drawFrame();
  s_tRender=s_tPush=s_pixels=0;
  if (ui::settings.vibration) motor::buzz(60, 160);                      // "Hallo"
  Serial.println("Befehle: b=Zeichentest t=antippen s=schuetteln z=muede i=Sensoren r0..r3=Drehung m=Menu n=Weiter +=Auswahl");
}

void loop() {
  static uint32_t last = micros(), nextFrame = last, statT = 0, frames = 0;
  static uint8_t curBright = 0;
  static Mood lastMood = Mood::AWAKE;
  static uint32_t sleepSince = 0; static bool screenOff = false;

  if(cloud::takeTimeSync())refreshClock(true);
  if(!standbyMode)senseHardware(millis());
  if(ui::cell.low)ui::noSleep=false;
  static bool wasPowered=false;
  bool powered=onCable();
  if(powered!=wasPowered&&!pocket)eye.poke();
  wasPowered=powered;
  eye.noSleep=ui::noSleep||powered;
  uint32_t now = micros();
  float dt = (now - last) / 1e6f; last = now;
  if (dt > 0.08f) dt = 0.08f;

  // The network task samples at 10 Hz. Avoid two cross-core queue
  // operations per spin while still publishing pocket transitions at once.
  static uint32_t cloudAt=0;
  static bool wasPocket=false;
  if(pocket!=wasPocket||millis()-cloudAt>=50){
    wasPocket=pocket;cloudAt=millis();
    if(cloud::tick(int(eye.mood()),eye.memory.bond,eye.personality.energy,eye.personality.curiosity,
                 CFG.colIris,CFG.colWhite,pocket,ecoNow())){
      ui::apply(CFG);eye.configure(CFG);s_force=true;
    }
  }
  if(standbyMode){
    // Touch IRQ is not reliable on all panels. Poll between light sleeps.
    sensors::service();
    int16_t x,y;
    bool down=touch::read(x,y)==touch::State::Down;
    static uint32_t lastCable=0;
    bool plugged=false;
    if(ui::energy.cell&&WiFi.getMode()==WIFI_OFF&&millis()-lastCable>=220){
      lastCable=millis();
      plugged=cableWake.update(batteryMv());
    }
    if(plugged||wakeHold.update(down,millis())||digitalRead(PIN_BOOT)==LOW){
      restartToken=plugged?cableToken:0;
      ESP.restart();
      return;
    }
    if(down||WiFi.getMode()!=WIFI_OFF||cloud::screen().busy){
      delay(40);
    }else{
      delay(10); // let the watchdog and network task run
      esp_err_t result=esp_sleep_enable_timer_wakeup(250000);
      if(result==ESP_OK){
        result=esp_light_sleep_start();
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
      }
      if(result!=ESP_OK)delay(120);
    }
    return;
  }
  if(pocket){
    handleButton();motor::update();
    // Two full upward swipes also work with the BOOT key inside a shell.
    static uint32_t first=0;
    static int from=-1,to=-1;
    sensors::service();
    int16_t x,y;
    auto state=touch::read(x,y);
    if(state==touch::State::Down){
      int lx,ly;physToLog(x,y,lx,ly);
      if(from<0)from=ly;
      to=ly;
    }else{
      if(pocket&&state==touch::State::Up&&from>330&&to<130){
        if(first&&millis()-first<2200){
          pocket=false;disp::sleep(false);disp::setBrightness(CFG.brightness);eye.poke();resetFace();first=0;
        }else first=millis();
      }
      from=-1;
    }
    delay(20);return;
  }
  handleSerial();
  if(millis()-lastClock>=30000)refreshClock();
  if(eye.settled()||eye.mood()==Mood::SLEEP)remember();
  handleButton();
  // Touch und Bewegungssensor 50x pro Sekunde lesen (reicht, und entlastet den I2C-Bus)
  static uint32_t lastIn = 0;
  if (millis() - lastIn >= 20) {
    float dIn = lastIn ? (millis() - lastIn) / 1000.0f : 0.02f;
    if (dIn > 0.1f) dIn = 0.1f;
    lastIn = millis();
    sensors::service();
    if (!ui::menu()) handleImu(dIn);
    else if(ui::dashboard()){
      static uint32_t lastLive=0;
      if(millis()-lastLive>=125){
        lastLive=millis();float x=0,y=0,z=0;
        bool ok=imu::read(x,y,z);mapAxes(x,y);
        ui::telemetry(ok,sensors::ready(I2C_TOUCH),x,y,z,imu::rotation());
      }
    }
    else if(ui::learningFlat()){
      float x=0,y=0,z=0;
      bool ok=imu::read(x,y,z);
      ui::flatSample(ok,x,y,z,dIn);
    }
    else if(ui::calibrating()){
      float x=0,y=0,z=0,ux,uy,h;
      bool ok=imu::read(x,y,z);
      mapAxes(x,y);
      if(ui::gravity(ok,x,y,z,dIn,ux,uy,h)){
        orientation=Orientation{};
        orientation.ux=ux;orientation.uy=uy;orientation.ready=true;
        handed=h;
        ui::calibrationDone(storeUpright());
      }
    }
    handleTouch();
    if(pocket){screenOff=false;sleepSince=0;curBright=0;return;}
    Calendar target;
    if(ui::takeTime(target)){
      bool ok=localClock::set(target);
      if(ok){networkClock=false;refreshClock();}
      ui::timeResult(ok&&eye.clock.date()==target.date()&&eye.clock.hour==target.hour&&eye.clock.minute==target.minute);
    }
  }

  if (ui::menu()) {
    eye.gravity(0,0);
    handling=Handling{}; jolts=Jolts{};
    screenOff=false; sleepSince=0; curBright=0;
    motor::update();
    if (ui::dirty() && bands[0]) {
      ui::paintMenu();
      drawRect({73,73,392,392});
    }
    nextFrame=micros();
    statT=0; frames=0; s_tRender=s_tPush=s_pixels=0;
    delay(2); return;
  }

  if (testing) {
    uint32_t ms = millis()-testStart;
    if (ms < 6000) {
      eye.setTilt(true,.86f*sinf(ms*.0027f),.49f*cosf(ms*.0039f));
    } else {
      testing = false; eye.setTilt(false,0,0);
      Serial.printf("Blicktest %.1f FPS, %u/%u Bilder ueber 16.67 ms\n",
                    1000.f*testFrames/ms,(unsigned)testSlow,(unsigned)testFrames);
    }
  }

  // Lange geschlafen -> Display ganz aus (spart Akku). Bewegung/Berührung weckt.
  if (eye.mood() == Mood::SLEEP) {
    if (!sleepSince) sleepSince = millis();
    if (!screenOff && (body.hidden||millis() - sleepSince > (ecoNow()?45000UL:600000UL))) { disp::setBrightness(0); disp::sleep(true); screenOff = true; }
  } else {
    sleepSince = 0;
    if (screenOff) { disp::sleep(false); screenOff = false; curBright = 0; s_force = true; nextFrame = now; }
  }

  // Accumulate short loop iterations. Keep easing stable even when the
  // display is idle and the CPU polls much faster than the panel.
  static float accumulated=0;
  accumulated+=dt;
  if(accumulated>=.004f || (int32_t)(now-nextFrame)>=0) {
    while(accumulated>.016667f){eye.update(.016667f);accumulated-=.016667f;}
    if(accumulated>0)eye.update(accumulated);
    accumulated=0;
  }
  if (eye.wantsBuzz() && ui::settings.vibration) motor::buzz(eye.mood() == Mood::DIZZY ? 220 : eye.mood() == Mood::SHAKE ? 80 : 70);
  motor::update();

  if (lastMood == Mood::SLEEP && eye.mood() != Mood::SLEEP) nextFrame = now;
  if (eye.mood() != lastMood) { lastMood = eye.mood(); Serial.printf("Stimmung: %s\n", moodName(lastMood)); }

  if (screenOff) { delay(20); return; }

  uint8_t b = powered?CFG.brightness:(uint8_t)(eye.brightness() * 255);
  if(ecoNow())b=min(int(b),ui::cell.low?58:115);
  if (abs((int)b - (int)curBright) > 2) { disp::setBrightness(b); curBright = b; }

  // Fester Takt, verpasste Termine nicht in einem Schub nachholen.
  static uint32_t peakUs = 0, drawUs = 0, overBudget = 0;
  now = micros();
  static float cost=15000;
  uint32_t budget=cost<16500?16667:cost<21600?22222:cost<32000?33333:40000;
  uint32_t frameUs=(eye.dreaming()||eye.peeking())?budget:eye.mood()==Mood::SLEEP&&millis()-sleepSince>1500?50000:
    eye.settled()&&!testing?33333:budget;
  if(ecoNow()&&frameUs<33333)frameUs=33333;
  if (bands[0] && (int32_t)(now - nextFrame) >= 0) {
    nextFrame=now+frameUs;
    if (drawFrame()) {
      uint32_t elapsed = micros() - now;
      cost+=.10f*(fminf(50000,elapsed)-cost);
      if (testing) { ++testFrames; if (elapsed > 16667) ++testSlow; }
      drawUs += elapsed;
      if (elapsed > peakUs) peakUs = elapsed;
      if (elapsed > frameUs) ++overBudget;
      frames++;
    }
  }
  if (millis() - statT > 5000) {
    if (statT) {
      float n = frames ? frames : 1;
      Serial.printf("%.1f Bilder/s | CPU beide Kerne %.1f ms, senden %.1f ms, %u Pixel pro Bild | Ziel %u Hz | %s\n",
                    frames * 1000.f / (millis() - statT), s_tRender / n / 1000.0f, s_tPush / n / 1000.0f,
                    (unsigned)(s_pixels / n), (unsigned)((1000000+frameUs/2)/frameUs), moodName(eye.mood()));
    }
    if (frames) Serial.printf("Bild gesamt %.1f ms | max %.1f ms | ueber Budget %u/%u (Zeichnen und Senden ueberlappen)\n",
      drawUs / (1000.f * frames), peakUs / 1000.f, (unsigned)overBudget, (unsigned)frames);
    peakUs = drawUs = overBudget = 0;
    statT = millis(); frames = 0; s_tRender = s_tPush = s_pixels = 0;
  }
}
