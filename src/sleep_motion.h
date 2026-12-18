#pragma once
#include "motions.h"
#include <math.h>
namespace rest {
inline float curve(float t) {
  t=fmaxf(0,fminf(1,t));return t*t*(3-2*t);
}
inline Pose settle(unsigned style,float t) {
  using animation::Key;
  // Each eight-second performance finishes with the same heavy lids.
  static const Key keys[][9]={
    {{0,0,0,100,0,0},{1050,-50,20,105,22,0},{2170,-25,55,111,59,0},{2420,6,-47,80,7,0},{3300,6,-30,105,20,0},{4650,32,55,112,65,0},{4970,0,-12,96,28,0},{6790,0,58,108,76,0},{8000,0,35,100,88,0}},
    {{0,0,0,100,0,0},{900,76,-21,94,15,0},{1920,76,-21,98,19,0},{2440,-69,0,90,12,0},{3710,-67,17,106,38,0},{4380,-22,35,112,47,0},{5590,44,55,114,57,0},{7020,17,50,109,75,0},{8000,0,35,100,88,0}},
    {{0,0,0,100,0,0},{840,0,30,106,30,0},{1760,0,-61,82,3,23},{2490,0,-79,74,0,40},{3510,0,-70,77,5,39},{4490,0,42,120,56,8},{5320,0,55,116,69,0},{6200,0,21,106,46,0},{8000,0,35,100,88,0}},
    {{0,0,0,100,0,0},{850,-49,14,109,13,16},{1870,60,21,114,23,24},{2970,-42,27,118,32,22},{4090,20,26,116,42,17},{5250,37,44,110,62,7},{6100,31,44,110,62,7},{7190,13,40,103,77,0},{8000,0,35,100,88,0}}
    ,// Nodding off twice, startled by the second dip.
    {{0,0,0,100,0,0},{1310,0,60,106,72,0},{1520,-45,-68,74,0,0},{2330,35,-20,96,10,0},{3990,8,66,119,84,0},{4230,0,-94,65,0,10},{4900,-27,-41,101,12,0},{6880,5,62,110,76,0},{8000,0,35,100,88,0}},
    // Watching a last light drift out of reach.
    {{0,0,0,100,0,0},{810,-72,-40,95,13,0},{1860,62,-60,82,5,0},{2910,83,0,98,25,0},{4040,-51,35,102,50,0},{4850,-28,-18,88,18,0},{5580,-32,7,101,31,0},{6950,-45,60,114,73,0},{8000,0,35,100,88,0}},
    // Curl into a pillow and briefly peek out.
    {{0,0,0,100,0,0},{910,47,5,102,12,9},{1980,70,42,115,31,21},{3340,60,58,118,55,18},{4610,44,55,106,76,8},{4970,8,-33,90,25,0},{5540,-36,-12,103,34,4},{6780,24,46,111,67,0},{8000,0,35,100,88,0}}
  };
  Pose p;animation::sample({keys[style%7],9},t,p);return p;
}
struct Dream {
  float lift[2]={},bend[2]={},shift=0,stretch=0;
  void sample(unsigned style,float t,float side) {
    *this=Dream{};
    float a=curve(t/.65f)*curve((4.8f-t)/.9f);
    if(a<=0)return;
    float wave=sinf(4.5f*t),flutter=sinf(13*t);
    int near=side<0?0:1;
    switch(style) {
      case 0: // dreaming of strokes
        bend[0]=bend[1]=-45*a;lift[0]=lift[1]=a*(12+3*wave);break;
      case 1: // two little ear-like twitches
        lift[near]=-a*16*fmaxf(0,flutter)*curve((2.3f-t)/.5f);
        lift[1-near]=-a*12*fmaxf(0,-flutter)*curve((t-2.2f)/.5f);break;
      case 2: // chasing something
        shift=side*a*22*wave;lift[0]=a*8*wave;lift[1]=-lift[0];break;
      case 3: // stretch, exhale
        stretch=a*11*sinf(1.25f*t);lift[0]=lift[1]=-a*13*sinf(1.25f*t);
        bend[0]=bend[1]=-a*18;break;
      case 4: // tuck into one side
        shift=side*a*19;lift[near]=a*13;lift[1-near]=-a*12;
        bend[near]=-a*28;break;
      case 6: // replay a circular rub
        shift=18*a*cosf(2.7f*t);lift[0]=lift[1]=12*a*sinf(2.7f*t);break;
      case 7: // a little charging pulse rolls across the lids
        for(int i=0;i<2;++i){
          float p=fmaxf(0,sinf(4*t-i*1.6f));
          bend[i]=-30*a*p;lift[i]=-12*a*p;
        }break;
      case 8: // shiver, then relax
        shift=6*a*flutter*curve((2.8f-t)/1.4f);
        stretch=9*a*curve((t-1.6f)/1.3f);bend[0]=bend[1]=-16*a;break;
      default: // sleepy giggle
        bend[0]=bend[1]=-a*41;lift[0]=lift[1]=a*(9-10*fabsf(wave));stretch=4*a*wave;
    }
  }
};
}
