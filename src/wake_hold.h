#pragma once
#include <stdint.h>
struct WakeHold {
  bool tracking=false;
  uint32_t start=0,last=0;
  bool update(bool down,uint32_t now){
    if(!down){tracking=false;return false;}
    if(!tracking||now-last>180){tracking=true;start=now;}
    last=now;
    return now-start>=2000;
  }
};
