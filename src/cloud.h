#pragma once
#include <stdint.h>
namespace cloud {
enum Action { None, Setup, Confirm, Cancel, Forget, Install, SyncNow };
struct Screen {
  char title[26]="UNGEKOPPELT", line[26]="STAR.NEVIP.DEV", detail[48]="";
  bool linked=false,portal=false,phone=false,confirm=false,busy=false,pairing=false;
  int update=0;
};
Screen screen();
void send(Action);
void approve(int version);
void begin();
bool takeTimeSync();
bool tick(int mood,float bond,float energy,float curiosity,uint16_t iris,uint16_t pupil,bool pocket,bool save=false);
void localColor();
void colors(uint16_t &iris,uint16_t &pupil);
}
