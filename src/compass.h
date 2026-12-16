#pragma once
#include <cmath>

// Gravity in board coordinates. USB down, right, up, left, then verify down.
struct Compass {
  int step=0;
  float x[5]={},y[5]={},held=0,ax=0,ay=0;
  int samples=0;
  void resetHold(){held=ax=ay=0;samples=0;}
  bool sample(float a,float b,float z,float dt){
    if(step>=5)return false;
    float length=sqrtf(a*a+b*b),g=length*length+z*z;
    if(length<.82f||g<.72f||g>1.31f||dt>.15f){resetHold();return false;}
    a/=length;b/=length;
    float dot=a*x[0]+b*y[0];
    if((step==1&&fabsf(dot)>.31f)||(step==2&&dot>-.95f)||
       (step==3&&a*x[1]+b*y[1]>-.95f)||(step==4&&dot<.97f)){
      resetHold();return false;
    }
    if(samples&&(ax*a+ay*b)<.994f*samples)resetHold();
    ax+=a;ay+=b;++samples;held+=dt;
    if(held<.8f||samples<8)return false;
    float r=sqrtf(ax*ax+ay*ay);
    x[step]=ax/r;y[step]=ay/r;
    ++step;resetHold();return step==5;
  }
  void axes(float &ux,float &uy,float &hand) const {
    // When USB points right, gravity points towards screen left.
    hand=(x[0]*(y[1]-y[3])-y[0]*(x[1]-x[3]))>0?1.f:-1.f;
    ux=x[0]-x[2]+x[4]+hand*(y[1]-y[3]);
    uy=y[0]-y[2]+y[4]-hand*(x[1]-x[3]);
    float r=sqrtf(ux*ux+uy*uy);ux/=r;uy/=r;
  }
};
