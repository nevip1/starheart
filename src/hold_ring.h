#pragma once
#include "eye.h"
#include <math.h>

// Clockwise progress, starting at twelve o'clock. Only refresh the new arc.
struct HoldRing {
  static constexpr unsigned Steps=96, Delay=240, Hold=2000;
  unsigned filled=0;
  static unsigned progress(unsigned ms) {
    if(ms<Delay)return 0;
    if(ms>=Hold)return Steps;
    return 1+(ms-Delay)*(Steps-1)/(Hold-Delay);
  }
  Rect advance(unsigned target) {
    if(target==filled)return {0,0,-1,-1};
    Rect r={465,465,0,0};
    for(unsigned i=filled;i<=target;++i) {
      float a=i*6.283185307f/Steps;
      int x=233+int(222*sinf(a)),y=233-int(222*cosf(a));
      if(x-9<r.x0)r.x0=x-9;
      if(x+9>r.x1)r.x1=x+9;
      if(y-9<r.y0)r.y0=y-9;
      if(y+9>r.y1)r.y1=y+9;
    }
    filled=target;return r;
  }
  void overlay(int y,int x0,int x1,uint16_t *out,int step,uint16_t color) const {
    if(!filled)return;
    float dy=y-232.5f;
    for(int x=x0;x<=x1;++x) {
      float dx=x-232.5f,d=dx*dx+dy*dy;
      if(d<218*218||d>226*226)continue;
      float a=atan2f(dx,-dy);
      if(a<0)a+=6.283185307f;
      if(a<=filled*(6.283185307f/Steps))out[(x-x0)*step]=color;
    }
  }
};
