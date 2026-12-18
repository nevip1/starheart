#pragma once
#include <stdint.h>
#include <cmath>

struct EnergyOptions {
  uint8_t mode=0,range=2,filter=1,cell=1,wear=1;
  bool saving(int percent,bool plugged,bool low)const{
    if(plugged||!cell||percent<0||percent>=35)return false;
    return mode!=2||low;
  }
  bool valid()const{return mode<3&&range<4&&filter<3&&cell<2&&wear<2;}
};
struct RadarSense {
  uint8_t frame[5]={},n=0;
  bool valid=false,nearby=false,seen=false;
  int cm=0;
  uint32_t last=0,edge=0,away=0,arrival=0;
  unsigned visits=0,packets=0;
  bool session=false;
  int raw=0,history[3]={},count=0,pos=0,votes=0;
  int baseline=0,trend=0;
  uint32_t reference=0,changed=0;
  uint16_t graph[16]={};
  unsigned head=0;
  void sample(uint32_t now,bool in,int distance,const EnergyOptions& o){
    expire(now);
    valid=true;last=now;++packets;
    raw=in?distance:0;
    graph[head++%16]=raw;
    // Do not feed missing echoes into the range filter as a zero-distance target.
    if(raw>0){
      history[pos]=raw;pos=(pos+1)%3;
      if(count<3)++count;
      if(count==3){
        int a=history[0],b=history[1],c=history[2];
        if(a>b){int t=a;a=b;b=t;}
        int mid=c<a?a:c>b?b:c;
        int gain=2+o.filter;
        if(!cm)cm=mid;
        else if(abs(mid-cm)>4)cm=(cm*(gain-1)+mid+gain/2)/gain;
      }
    }
    bool candidate=in&&raw>0&&o.range&&distance<=o.range*100+(nearby?20:0);
    if(!votes||candidate!=seen){seen=candidate;edge=now;votes=1;}
    else if(votes<4)++votes;
    if(votes>=3&&now-edge>=(seen?200u+400u*o.filter:3000u+2000u*o.filter)){
      if(seen&&!nearby&&count==3&&cm<=o.range*100+5){
        nearby=true;
        if(!session){arrival=now;++visits;session=true;}
        baseline=cm;reference=now;
      }else if(!seen){
        if(session)away=now;
        session=nearby=false;trend=baseline=0;
        if(!in)cm=count=pos=0;
      }
    }
    if(!candidate||!nearby||now-reference>4000){
      baseline=cm;reference=now;trend=0;
    }else if(abs(cm-baseline)>=35){
      trend=cm<baseline?1:-1;changed=reference=now;baseline=cm;
    }else if(now-changed>1200)trend=0;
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
    if(valid&&now-last>8000){// Only confirmed absence ends a visit. Silence means unknown.
      valid=seen=nearby=false;cm=raw=count=pos=votes=trend=baseline=0;n=0;}
  }
};
struct CellSense {
  int mv=0,percent=-1,base=0,peak=0,stable=0,minutes=-1,start=0;
  uint32_t anchor=0,rise=0,since=0;
  bool charging=false,low=false,unplugged=false;
  bool external=false;
  // A full battery can plateau for hours. Remember an observed connection
  // separately from the "voltage rising" indication.
  bool powered()const{return external||charging;}
  void cableStart(uint32_t now){
    external=charging=true;
    rise=lastEdge=now;peak=mv;minutes=-1;start=0;up=down=0;
  }
  int reference=0;
  unsigned up=0,down=0;
  uint32_t lastEdge=0;
  static int estimate(int v){
    const int table[]={3300,3550,3660,3720,3760,3800,3850,3910,3980,4070,4200};
    for(int i=1;i<=10;i++)if(v<table[i])
      return v<=3300?0:10*(i-1)+10*(v-table[i-1])/(table[i]-table[i-1]);
    return 100;
  }
  // Estimate only. Voltage rebound after load changes can mimic a charger.
  void sample(int raw,uint32_t now){
    if(raw<2800||raw>4320){*this=CellSense{};return;}
    // Separate sustained steps from the slow percentage filter. Require
    // three consistent samples and a minimum interval between edges.
    unplugged=false;
    if(!reference)reference=raw;
    if(!powered()){
      if(raw-reference>=85)++up;
      else {up=0;reference=(reference*7+raw+4)/8;}
      if(up>=3&&(!lastEdge||now-lastEdge>=1500)){
        cableStart(now);peak=raw;
      }
    }else{
      if(raw<peak-65)++down;else down=0;
      if(down>=3&&now-lastEdge>=1200){
        external=charging=false;unplugged=true;reference=base=raw;anchor=lastEdge=now;up=down=0;
        mv=raw;
      }
    }
    mv=mv?(mv*3+raw+2)/4:raw;
    if(stable<5){++stable;base=mv;anchor=now;return;}
    percent=estimate(mv);low=percent<=(low?22:15);
    if(!start){start=percent;since=now;}
    if(!powered()){
      if(mv<base||now-anchor>60000){base=mv;anchor=now;}
      if(mv-base>=90&&now-anchor>=6000&&now-lastEdge>3000){cableStart(now);}
      else if(now-since>=600000&&start-percent>=5)
        minutes=int((now-since)/60000)*percent/(start-percent);
    }else{
      start=0;
      if(mv>peak+8){peak=mv;rise=now;charging=true;}
      if(charging&&now-rise>240000)charging=false;
    }
  }
};
