#pragma once
#include <math.h>
#include <stdint.h>
#include "motions.h"

struct Calendar {
  int year=0,month=0,day=0,hour=0,minute=0;
  bool valid()const{
    const int days[]={0,31,28,31,30,31,30,31,31,30,31,30,31};
    return year>=2025&&year<=2099&&month>=1&&month<=12&&day>=1&&
      day<=days[month]+(month==2&&year%4==0)&&hour>=0&&hour<24&&minute>=0&&minute<60;
  }
  int date()const{return year*10000+month*100+day;}
  bool night()const{return valid()&&(hour>=22||hour<7);}
  Motion holiday()const{
    if(!valid())return Motion::Count;
    if(month==12&&day>=24&&day<=26)return Motion::Snow;
    if(month==2&&day==14)return Motion::Valentine;
    if(month==10&&day==31)return Motion::Ghost;
    if((month==1&&day==1)||(month==12&&day==31))return Motion::Fireworks;
    return Motion::Count;
  }
};
struct Memories {
  uint32_t version=1,lastEvent=0;
  float bond=0,side=0;
  uint32_t lastMinute=0,midnight=0;
  uint8_t hours[24]={},colors[5]={},mood=0,experience=0;
  // Older version 1 records ended on a four-byte boundary.
  alignas(4) uint8_t gestures[3]={}; // slow, brisk, circular
  bool likes(unsigned i) const {
    return i<3&&gestures[i]>=4&&gestures[i]>gestures[(i+1)%3]&&gestures[i]>gestures[(i+2)%3];
  }
  unsigned favorite()const{
    unsigned best=0;
    for(unsigned i=1;i<5;i++)if(colors[i]>colors[best])best=i;
    return best;
  }
  void count(uint8_t *bins,int size,int i){
    if(i<0||i>=size)return;
    if(bins[i]==255)for(int j=0;j<size;j++)bins[j]/=2;
    bins[i]++;
  }
  bool record(const Calendar &c){
    if(!c.valid())return false;
    unsigned stamp=((c.year*12+c.month)*32+c.day)*1440+c.hour*60+c.minute;
    bool reunion=lastMinute&&stamp>lastMinute+179;
    if(stamp!=lastMinute)count(hours,24,c.hour);
    lastMinute=stamp;
    return reunion;
  }
  bool valid()const{return version==1&&bond>=0&&bond<=1&&fabsf(side)<=1;}
  void cuddle(float x,float quality){
    bond=fminf(1,bond+.024f*quality);
    side+=.16f*quality*(x-side);
  }
};
struct Spring {
  float v=0;
  float step(float x,float target,float speed,float dt){
    // Substeps keep the same response when frames are dropped.
    while(dt>0){
      float h=fminf(dt,.005f);dt-=h;
      v+=h*(speed*speed*(target-x)-1.65f*speed*v);
      x+=h*v;
    }
    if(fabsf(x-target)<.0008f&&fabsf(v)<.012f){v=0;return target;}
    return x;
  }
};
struct Trace {
  float winding=0,length=0,sum=0;
  int x=0,y=0,n=0;
  void point(int a,int b){
    int u=a-233,v=b-233;
    if(n){
      float dx=u-x,dy=v-y;
      length+=sqrtf(dx*dx+dy*dy);
      if(u*u+v*v>900&&x*x+y*y>900){
        float turn=atan2f(x*v-y*u,x*u+y*v);
        if(fabsf(turn)<1.3f)winding+=turn;
      }
    }
    x=u;y=v;sum+=u;++n;
  }
  bool circle()const{return n>=9&&length>220&&fabsf(winding)>5.35f;}
  float side()const{return n?sum/n/233.f:0;}
};
// Hardware revisions and mounting can reverse Z. Only use face-down sleep
// after an explicit flat, screen-up measurement. Bit 6 is the validity flag.
struct FlatGuide {
  float held=0;
  bool negative=false;
  static float normalized(uint8_t flags,float z){
    if(!(flags&64))return 0;
    return (flags&32)?-z:z;
  }
  bool sample(bool ok,float x,float y,float z,float dt,uint8_t& flags){
    if(!ok||!(fabsf(z)>.90f&&fabsf(z)<1.1f&&x*x+y*y<.05f)){
      held=0;return false;
    }
    if(negative!=(z<0)){negative=z<0;held=0;}
    held+=fminf(dt,.04f);
    if(held<1.5f)return false;
    flags=(flags&~32)|64|(negative?32:0);
    return true;
  }
};

struct Body {
  float face=0,spin=0,rest=0,half=0,cool=0;
  int sign=0,turns=0;
  bool armed=false,hidden=false;
  enum Event{None,Hide,Reveal,Whirl,Rock};
  Event sample(float dt,float z,float jerk,float rate,bool rocking){
    cool=fmaxf(0,cool-dt);
    if(hidden){
      face=z>-.6f?face+dt:0;
      if(face>.24f){hidden=false;face=0;return Reveal;}
      return None;
    }
    face=z<-.87f&&jerk<.09f?face+dt:0;
    if(face>1.3f){hidden=true;face=0;armed=false;spin=0;return Hide;}
    if(fabsf(rate)>125&&cool==0){
      if(spin*rate<0)spin=0;
      spin+=rate*dt;
      if(fabsf(spin)>175){cool=3;spin=0;return Whirl;}
    }else spin=0;
    if(!rocking)return None;
    rest=jerk<.06f&&fabsf(rate)<5?rest+dt:0;
    if(rest>1.5f){armed=true;turns=sign=0;half=0;}
    if(jerk>.28f||fabsf(rate)>90){armed=false;turns=0;}
    if(!armed)return None;
    half+=dt;
    int dir=rate>18?1:rate< -18?-1:0;
    if(dir&&dir!=sign){
      turns=sign&&half>.62f&&half<1.65f?turns+1:0;
      half=0;sign=dir;
      if(turns>=6){armed=false;return Rock;}
    }
    return None;
  }
};
