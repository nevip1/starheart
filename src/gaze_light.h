#pragma once
#include "eye.h"
#include <cmath>

// A small moving reflection on the lower rim, in logical screen coordinates.
// One writer before the render jobs, then immutable on both cores.
struct GazeLight {
  int center=233, level=0;
  uint16_t color=0;
  uint16_t palette[64]={};
  int ridge[466]={};
  Rect area={0,0,-1,-1};

  bool update(float gaze,float open,uint16_t rgb) {
    int next=233+(int)lroundf(105*fmaxf(-1,fminf(1,gaze)));
    int power=(int)lroundf(56*fmaxf(0,fminf(1,open)));
    if(!power&&!level)return false;
    if(next==center&&power==level&&rgb==color)return false;
    if(!level||rgb!=color) {
      for(int i=0;i<64;i++)
        palette[i]=((((rgb>>11)*i+31)/63)<<11) |
                   (((((rgb>>5)&63)*i+31)/63)<<5) |
                   (((rgb&31)*i+31)/63);
      if(!ridge[233])for(int x=80;x<=386;x++){
        float dx=x-232.5f;
        ridge[x]=(int)lroundf(232.5f+sqrtf(225*225-dx*dx));
      }
    }
    center=next; level=power; color=rgb;
    int a=center-42,b=center+42;
    int low=ridge[a]<ridge[b]?ridge[a]:ridge[b];
    int high=a<=233&&b>=233?ridge[233]:(ridge[a]>ridge[b]?ridge[a]:ridge[b]);
    area=level?Rect{(int16_t)a,(int16_t)(low-6),(int16_t)b,(int16_t)(high+6)}:Rect{0,0,-1,-1};
    return true;
  }
  void overlay(int y,int left,int right,uint16_t *dst,int step)const {
    if(!level||y<area.y0||y>area.y1)return;
    const int end=right<area.x1?right:area.x1;
    for(int x=left>area.x0?left:area.x0;x<=end;x++){
      int dy=y-ridge[x];
      if(dy<-6||dy>6)continue;
      int dx=x-center;
      int weight=(1764-dx*dx)*(49-dy*dy)/338;
      auto &pixel=dst[(x-left)*step];
      if(!pixel)pixel=palette[(weight*weight*level+32768)>>16];
    }
  }
};
