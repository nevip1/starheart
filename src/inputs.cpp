#include "motion_health.h"
// inputs.cpp – Touch, IMU und Motor
// Touch und IMU teilen sich den I2C-Bus (SDA 47, SCL 48). Initialisierung in sensors::begin().
#include "inputs.h"
#include "board.h"
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <initializer_list>

static bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
// Keep register selection and read together (repeated START). A NACK is
// not evidence for switching protocols. Probe offline devices first.
static bool responds(uint8_t addr){
  Wire.beginTransmission(addr);
  return Wire.endTransmission(true)==0;
}
static bool i2cRead(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (size_t)n, true) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}

// Separate Fehlerzähler: ein ausgefallener Sensor blockiert nicht den anderen.
namespace sensors {
struct Device {
  uint8_t addr;
  const char *name;
  bool online;
  uint32_t retry, errors, reads;
  uint8_t streak;
};
static Device panel = {I2C_TOUCH,"Touch",false,0,0,0,0};
static unsigned frozen=0;
static Device motion = {I2C_IMU,"IMU",false,0,0,0,0};
static bool bus = false;
static uint32_t resetAt, lastTouchAttempt;
static volatile bool touchPending = false;
static bool touchIRQSeen=false, touchMissing=false;
static bool linesLow(){
  return !gpio_get_level((gpio_num_t)PIN_I2C_SDA)||!gpio_get_level((gpio_num_t)PIN_I2C_SCL);
}
static bool busFault=false;
static void ARDUINO_ISR_ATTR touchEdge() { touchPending = true; }
static bool due(uint32_t now,uint32_t at) { return (int32_t)(now-at)>=0; }

static void startBus() {
  bus = Wire.begin(PIN_I2C_SDA,PIN_I2C_SCL,100000);
  if (bus) Wire.setTimeOut(20);   // bound stalls to one input interval
  else Serial.println("I2C: Wire.begin fehlgeschlagen");
  resetAt = millis()+5000;
}

static void failed(Device &d) {
  d.online=false;
  if (&d==&panel) {touchPending=false;lastTouchAttempt=millis();}
  ++d.errors;
  if (d.streak<6) ++d.streak;
  // A single missing slave must never tear down a healthy shared bus.
  if (d.streak>=2 && ((!panel.online && !motion.online) ||
      linesLow())) busFault=true;
  uint32_t wait=125u << (d.streak-1);
  if (&d==&panel && d.streak==6) wait=30000;
  d.retry=millis()+wait;
  if (d.streak==1 || (d.streak==6 && (d.errors%8==6)))
    Serial.printf("I2C %s 0x%02X Fehler #%u, erneuter Versuch in %u ms\n",
                  d.name,d.addr,(unsigned)d.errors,(unsigned)wait);
}
static void success(Device &d) {
  if (d.streak) Serial.printf("I2C %s 0x%02X wieder OK\n",d.name,d.addr);
  d.streak=0;
  ++d.reads;
}
static void connect(Device &d) {
  if (d.online || !due(millis(),d.retry)) return;
  if (&d==&panel) {lastTouchAttempt=millis();touchPending=false;}
  bool ack=responds(d.addr);
  if(&d==&panel)touchMissing=!ack;
  if(!ack){failed(d);return;}
  d.online = d.addr==I2C_TOUCH ? touch::begin() : imu::begin();
  if (!d.online) failed(d);
}
// Called only with Wire released. Let the pull-ups raise each line;
// never drive it high against a device holding it low.
static void clearLines(){
  pinMode(PIN_I2C_SDA,INPUT_PULLUP);
  pinMode(PIN_I2C_SCL,INPUT_PULLUP);
  delayMicroseconds(10);
  if(digitalRead(PIN_I2C_SDA)||!digitalRead(PIN_I2C_SCL))return;
  pinMode(PIN_I2C_SCL,OUTPUT_OPEN_DRAIN);
  for(int i=0;i<9&&!digitalRead(PIN_I2C_SDA);++i){
    digitalWrite(PIN_I2C_SCL,LOW);delayMicroseconds(6);
    digitalWrite(PIN_I2C_SCL,HIGH);delayMicroseconds(6);
    if(!digitalRead(PIN_I2C_SCL))return;
  }
  digitalWrite(PIN_I2C_SCL,LOW);
  pinMode(PIN_I2C_SDA,OUTPUT_OPEN_DRAIN);
  digitalWrite(PIN_I2C_SDA,LOW);delayMicroseconds(6);
  digitalWrite(PIN_I2C_SCL,HIGH);delayMicroseconds(6);
  digitalWrite(PIN_I2C_SDA,HIGH);delayMicroseconds(6);
}
void service() {
  const uint32_t now=millis();
  if ((!bus||busFault)&&due(now,resetAt)) {
    busFault=false;
    const bool stuck=bus&&linesLow();
    if(!bus||stuck||(!panel.online&&!motion.online)){
      if(bus)Wire.end();
      bus=false;clearLines();
      // Preserve offline deadlines. Revalidate only previously live devices.
      for(Device* d:{&panel,&motion})if(d->online){d->online=false;d->retry=now+20;}
      startBus();
      if(bus)Serial.println("I2C: shared bus recovered");
    }
  }
  if(!bus)return;
  connect(motion);
  // A real finger IRQ may wake a sleeping controller before its next poll.
  // Never send a register transaction on a stale or unacknowledged edge.
  if(!panel.online&&touchMissing&&touchPending&&now-lastTouchAttempt>=500&&!due(now,panel.retry)){
    touchPending=false;lastTouchAttempt=now;
    if(responds(panel.addr))panel.retry=now;
  }
  connect(panel);
}
void begin() {
  pinMode(PIN_TOUCH_INT,INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_TOUCH_INT),touchEdge,FALLING);
  startBus();
  panel.retry=motion.retry=millis();
  service();
}
bool ready(uint8_t addr) { return addr==I2C_TOUCH ? panel.online : motion.online; }
void report() {
  Serial.printf("IMU frozen samples recovered or pending: %u\n",frozen);
  for (Device *d : {&panel,&motion})
    Serial.printf("I2C %s 0x%02X %s | Reads %u | Errors %u\n",d->name,d->addr,
                  d->online?"OK":"OFFLINE",(unsigned)d->reads,(unsigned)d->errors);
}
}

namespace touch {
bool begin() {
  uint8_t count;
  // Keine Modus-Schreibzugriffe beim Wiederverbinden. TP_RESET ist auch LCD_RESET.
  return i2cRead(I2C_TOUCH,0x02,&count,1) && (count&15)<=2;
}
State read(int16_t &x, int16_t &y) {
  static bool tracking=false;
  static uint32_t lastPoll=0;
  if (!sensors::panel.online) { tracking=false; return State::Error; }
  // Ein aktiver Finger wird bis zum Loslassen verfolgt. Langsames Polling
  // im Leerlauf dient als Rückfall für Platinen ohne angeschlossenes TP_INT.
  bool interrupt=sensors::touchPending;
  const uint32_t idlePoll=sensors::touchIRQSeen?500:100;
  if (!tracking && !interrupt && millis()-lastPoll<idlePoll &&
      digitalRead(PIN_TOUCH_INT)!=LOW && sensors::panel.reads) return State::Up;
  sensors::touchPending=false;
  lastPoll=millis();
  uint8_t b[5];
  // Status und Koordinaten als ein zusammenhängender Registerblock.
  if (!i2cRead(I2C_TOUCH,0x02,b,sizeof(b))) {
    tracking=false;
    sensors::failed(sensors::panel);
    return State::Error;
  }
  if((b[0]&15)>2){tracking=false;sensors::failed(sensors::panel);return State::Error;}
  sensors::success(sensors::panel);
  tracking=(b[0]&15)!=0;
  if (!tracking) return State::Up;
  if(interrupt)sensors::touchIRQSeen=true;
  x=((b[1]&15)<<8)|b[2]; y=((b[3]&15)<<8)|b[4];
  if (x>=LCD_W || y>=LCD_H) return State::Error;
  return State::Down;
}
}

namespace imu {
static MotionHealth health;
static float rate=0;
float rotation(){return rate;}
bool begin() {
  uint8_t who=0;
  if (!i2cRead(I2C_IMU,0,&who,1) || who!=0x05) return false;
  health=MotionHealth{};
  if(!i2cWrite(I2C_IMU,0x08,0))return false;
  return i2cWrite(I2C_IMU,0x02,0x40) && // Register automatisch weiterzählen
         i2cWrite(I2C_IMU,0x03,0x16) && // ±4 g
         i2cWrite(I2C_IMU,0x04,0x56) && // 512 deg/s, 64 LSB per deg/s
         i2cWrite(I2C_IMU,0x08,0x03);
}
bool read(float &ax, float &ay, float &az) {
  if (!sensors::motion.online) return false;
  uint8_t b[12];
  if (!i2cRead(I2C_IMU,0x35,b,12)) {
    sensors::failed(sensors::motion);
    return false;
  }
  int16_t x=(int16_t)(b[0]|(b[1]<<8)),y=(int16_t)(b[2]|(b[3]<<8)),z=(int16_t)(b[4]|(b[5]<<8));
  if(!health.fresh(millis(),x,y,z)){
    ++sensors::frozen;
    sensors::failed(sensors::motion);
    return false;
  }
  sensors::success(sensors::motion);
  const float k=1.f/8192.f;
  rate=int16_t(b[10]|(b[11]<<8))/64.f;
  ax=x*k;ay=y*k;az=z*k;
  return true;
}
}

// ---------------- Vibrationsmotor (PWM über AO3400) ----------------
namespace motor {
static uint32_t s_until = 0;
static bool s_on = false;
void begin() {
#if MOTOR_ENABLED
  ledcAttach(PIN_MOTOR, 20000, 8);   // 20 kHz: nicht hörbar
  ledcWrite(PIN_MOTOR, 0);
#endif
}
void buzz(uint16_t ms, uint8_t strength) {
#if MOTOR_ENABLED
  ledcWrite(PIN_MOTOR, strength);
  s_until = millis() + ms; s_on = true;
#else
  (void)ms; (void)strength;
#endif
}
void update() {
#if MOTOR_ENABLED
  if (s_on && (int32_t)(millis() - s_until) >= 0) { ledcWrite(PIN_MOTOR, 0); s_on = false; }
#endif
}
}  // namespace motor

#include "companion.h"
namespace localClock {
static int dec(uint8_t n){return (n&15)>9?-1:(n>>4)*10+(n&15);}
static uint8_t bcd(int n){return (n/10)*16+n%10;}
bool read(Calendar &c){
  uint8_t reg[7],mode;
  if(!sensors::bus||!i2cRead(0x51,0,&mode,1)||(mode&0x22)||!i2cRead(0x51,4,reg,7)||(reg[0]&128))return false;
  Calendar v{2000+dec(reg[6]),dec(reg[5]),dec(reg[3]),dec(reg[2]),dec(reg[1])};
  if(!v.valid())return false;
  c=v;return true;
}
bool set(const Calendar &c,int second){
  if(!c.valid()||second<0||second>59)return false;
  uint8_t mode;
  if(!sensors::bus||!i2cRead(0x51,0,&mode,1)||!i2cWrite(0x51,0,mode&~0x22))return false;
  const int m[]={0,3,2,5,0,3,5,1,4,6,2,4};
  int y=c.year-(c.month<3);
  int weekday=(y+y/4-y/100+y/400+m[c.month-1]+c.day)%7;
  Wire.beginTransmission(0x51);Wire.write(4);Wire.write(bcd(second));
  for(int n:{c.minute,c.hour,c.day,weekday,c.month,c.year-2000})Wire.write(bcd(n));
  return Wire.endTransmission()==0;
}
}

void imu::standby(){if(sensors::ready(I2C_IMU))i2cWrite(I2C_IMU,0x08,0);}
void motor::stop(){
#if MOTOR_ENABLED
  ledcWrite(PIN_MOTOR,0);
#endif
  s_on=false;
}
