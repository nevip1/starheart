#pragma once
#include <stdint.h>
struct MotionHealth {
  uint32_t last=0,changed=0;
  int16_t px=0,py=0,pz=0;
  bool seen=false;
  bool fresh(uint32_t now,int16_t x,int16_t y,int16_t z){
    if(!seen||now-last>350||x!=px||y!=py||z!=pz)changed=now;
    last=now;seen=true;px=x;py=y;pz=z;
    return now-changed<1800;
  }
};
struct WakeMotion {
  float evidence=0;
  unsigned hits=0;
  bool sample(float dt,float jerk,float drift){
    if(jerk>.105f||drift>.22f){
      evidence+=dt>.04f?.04f:dt;
      ++hits;
    }else{
      evidence-=dt*2;
      if(evidence<=0){evidence=0;hits=0;}
    }
    return hits>=3&&evidence>=.065f;
  }
};
