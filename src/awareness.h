#pragma once
#include <stdint.h>
#include <cmath>

struct EnergyOptions {
  uint8_t mode=0,range=2,filter=1,cell=0,wear=1;
  bool valid()const{return mode<3&&range<4&&filter<3&&cell<2&&wear<2;}
};
struct RadarSense {
  uint8_t frame[5]={},n=0;
  bool valid=false,nearby=false,seen=false;
  int cm=0;
  uint32_t last=0,edge=0,away=0,arrival=0;
  unsigned visits=0;
  void sample(uint32_t now,bool in,int distance,const EnergyOptions& o){
    valid=true;last=now;cm=in?distance:0;
    bool candidate=in&&o.range&&distance<=o.range*100+(nearby?20:0);
    if(candidate!=seen){seen=candidate;edge=now;}
    if(seen!=nearby&&now-edge>=(seen?200u+400u*o.filter:3000u+2000u*o.filter)){
      nearby=seen;
      if(nearby){arrival=now;++visits;}else away=now;
    }
  }
  void feed(uint8_t b,uint32_t now,const EnergyOptions& o){
    if(!n&&b!=0x6e)return;
    frame[n++]=b;
    if(n<5)return;
    n=0;
    int d=frame[2]+256*frame[3];
    if(b==0x62&&frame[1]<=3&&(frame[1]<2||d<=1000))
      sample(now,frame[1]>=2,d,o);
    else for(int i=1;i<5;i++)if(n||frame[i]==0x6e)frame[n++]=frame[i];
  }
  void expire(uint32_t now){
    if(valid&&now-last>8000){valid=seen=nearby=false;cm=0;away=now;n=0;}
  }
};
struct CellSense {
  int mv=0,percent=-1,base=0,peak=0,stable=0,minutes=-1,start=0;
  uint32_t anchor=0,rise=0,since=0;
  bool charging=false,low=false;
  static int estimate(int v){
    const int table[]={3300,3550,3660,3720,3760,3800,3850,3910,3980,4070,4200};
    for(int i=1;i<=10;i++)if(v<table[i])
      return v<=3300?0:10*(i-1)+10*(v-table[i-1])/(table[i]-table[i-1]);
    return 100;
  }
  // Estimate only. Voltage rebound after load changes can mimic a charger.
  void sample(int raw,uint32_t now){
    if(raw<2800||raw>4320){*this=CellSense{};return;}
    mv=mv?(mv*3+raw+2)/4:raw;
    if(stable<5){++stable;base=mv;anchor=now;return;}
    percent=estimate(mv);low=percent<=(low?22:15);
    if(!start){start=percent;since=now;}
    if(!charging){
      if(mv<base||now-anchor>60000){base=mv;anchor=now;}
      if(mv-base>=90&&now-anchor>=6000){charging=true;peak=mv;rise=now;minutes=-1;start=0;}
      else if(now-since>=600000&&start-percent>=5)
        minutes=int((now-since)/60000)*percent/(start-percent);
    }else{
      start=0;
      if(mv>peak+8){peak=mv;rise=now;}
      if(mv<peak-65||now-rise>240000){charging=false;anchor=now;base=mv;}
    }
  }
};
