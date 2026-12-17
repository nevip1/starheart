#pragma once
struct FakeWire {
  bool touch=true,imu=true,readFails=false,beginOK=true;
  int addr=0,writes=0,probes=0,ends=0,reads=0;
  bool begin(int,int,int){return beginOK;}
  void end(){ends++;}
  void setTimeOut(int){}
  void beginTransmission(int a){addr=a;writes=0;}
  void write(int){++writes;}
  int endTransmission(bool stop=true){
    if(!writes&&addr==0x38)++probes;
    return (addr==0x38?touch:imu)&&!stuck?0:2;
  }
  int requestFrom(int a,size_t n,bool){
    if(a==0x38){++reads;if(readFails||!touch)return 0;}
    return n;
  }
  int read(){return addr==0x6B?5:0;}
} Wire;
