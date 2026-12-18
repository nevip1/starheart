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

// A sleeping board has no VBUS input. Learn the resting battery voltage
// after display and radio shut down, then require a sustained upward edge.
struct CableWake {
  int base=0;
  unsigned settling=0,rising=0;
  bool update(int mv){
    if(mv<2800||mv>4320){rising=0;return false;}
    if(settling<8){base=mv;++settling;return false;}
    if(mv-base>=85)return ++rising>=3;
    rising=0;
    base=(base*7+mv+4)/8;
    return false;
  }
};
