#pragma once
#include <stdint.h>
namespace cloud {
enum Action { None, Setup, Confirm, Cancel, Forget, Install };
struct Screen {
  char title[26]="NOT LINKED", line[26]="STAR.NEVIP.DEV", detail[26]="";
  bool linked=false,portal=false,phone=false,confirm=false,busy=false;
  int update=0;
};
Screen screen();
void send(Action);
void begin();
bool tick(int mood,float bond,float energy,float curiosity,uint16_t iris,uint16_t pupil,bool pocket);
void localColor();
void colors(uint16_t &iris,uint16_t &pupil);
}
