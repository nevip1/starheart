#pragma once
#include <stdint.h>
#include "eye_config.h"
#include "eye.h"

namespace ui {
struct Settings {
  uint8_t brightness = 3, sleep = 1, color = 0, vibration = 1, reserved = 0;
};
extern Settings settings;
extern Pack imported;
inline unsigned sensitivity(int shift){return ((settings.reserved>>shift&3)+1)%3;}
inline float gain(int shift){return .78f+.22f*sensitivity(shift);}
inline bool rocking(){return settings.reserved&16;}
bool learningFlat();
void flatSample(bool ok,float x,float y,float z,float dt);
void showClock(Calendar value);
bool takeTime(Calendar &out);
void timeResult(bool ok);
enum class Action { Next, Select, Back };
void init();
void apply(EyeConfig &cfg);
bool enabled();
bool enter();
void leave();
bool menu();
bool action(Action a); // true if menu should close
bool dirty();
bool holdOnline(int x,int y,uint32_t duration);
bool gesture(int x,int y,int endX,int endY);
void paintMenu();
enum class Request {None,Pocket,Off,Reset,Gift};
Request takeRequest();
void resetFailed();
bool dashboard();
void telemetry(bool ok,bool touch,float x,float y,float z,float rate);
void favorite(unsigned color);
bool calibrating();
bool gravity(bool ok,float x,float y,float z,float dt,float &ux,float &uy,float &hand);
void calibrationDone(bool saved);
bool beginBoot(unsigned variant=0,bool welcome=false);
bool builtInBoot();
bool shutdownFrame(uint32_t elapsed, Rect &area,void (*send)(const Rect&));
void endBoot();
void renderRow(int y, int x0, int x1, uint16_t *out, int step);
}

#include "awareness.h"
namespace ui {
extern EnergyOptions energy;
extern RadarSense radar;
extern CellSense cell;
extern bool worn;
extern bool noSleep;
void refreshEnergy();
struct Startup {
  bool touch=false,motion=false,radar=false,battery=false;
  bool ready()const{return touch&&motion&&radar&&battery;}

};
bool loadingFrame(uint32_t elapsed,bool ready,Rect &area,void (*send)(const Rect&));
}
