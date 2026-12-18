#include "awareness.h"
#include <cassert>
#include <cstdio>
int main(){
 EnergyOptions o;RadarSense r;
 for(int mode=0;mode<3;++mode){
   EnergyOptions options;options.mode=mode;
   assert(!options.saving(-1,false,false));
   assert(!options.saving(35,false,false));
   assert(!options.saving(100,false,false));
   assert(options.saving(34,false,false)==(mode!=2));
   assert(options.saving(15,false,true));
   assert(!options.saving(15,true,true));
   options.cell=0;
   assert(!options.saving(20,false,true));
 }
 auto report=[&](uint32_t t,int cm){
   uint8_t bytes[]={110,uint8_t(cm?2:0),uint8_t(cm),uint8_t(cm>>8),98};
   for(auto b:bytes)r.feed(b,t,o);
 };
 r.feed(5,0,o);report(5,150);assert(!r.nearby);
 report(305,150);report(610,150);assert(r.nearby&&r.visits==1);
 report(720,215);assert(r.nearby);
 report(1000,0);report(3000,0);report(6001,0);assert(!r.nearby);
 report(6500,110);report(7000,110);report(7500,110);assert(r.visits==2);
 r.expire(16000);assert(!r.valid&&!r.nearby);
 report(UINT32_MAX-400,82);report(20,82);report(350,82);assert(r.nearby&&r.visits==2);
 report(600,280);report(850,82);report(1100,82);
 assert(r.cm==82&&r.trend==0&&r.visits==2);
 for(int i=1;i<=8;i++)report(1100+i*200,160);
 assert(r.trend==-1);
 for(int i=1;i<=7;i++)report(2700+i*200,60);
 assert(r.trend==1&&r.visits==2);
 report(4300,0);report(4500,60);assert(r.nearby&&r.cm>0);
 assert(o.cell==1);
 CellSense fast;
 for(int i=1;i<=8;i++)fast.sample(3780,i*250);
 fast.sample(4090,2250);fast.sample(3780,2500);assert(!fast.charging);
 for(int i=11;i<=13;i++)fast.sample(3910,i*250);
 assert(fast.charging);
 for(int i=14;i<=21;i++)fast.sample(3910,i*250);
 fast.sample(3750,5500);fast.sample(3910,5750);assert(fast.charging);
 for(int i=24;i<=26;i++)fast.sample(3780,i*250);
 assert(!fast.charging&&fast.unplugged);
 fast.sample(3780,6750);assert(!fast.unplugged);
 CellSense dock;
 for(int i=1;i<=8;i++)dock.sample(3950,i*250);
 dock.cableStart(2100);
 for(int i=9;i<=1200;i++)dock.sample(3950,i*250);
 assert(!dock.charging&&dock.powered());
 for(int i=1201;i<=1203;i++)dock.sample(3800,i*250);
 assert(!dock.powered()&&dock.unplugged);
 CellSense c;
 for(int i=1;i<=8;i++)c.sample(3800,i*1000);
 assert(c.percent==50&&!c.charging);
 for(int i=9;i<=24;i++)c.sample(3950,i*1000);
 assert(c.charging);
 for(int i=25;i<=65;i++)c.sample(3450,i*1000);
 assert(!c.charging&&c.low);
 c.sample(0,66000);assert(c.percent==-1&&!c.low);
 puts("Presence, loss, rollover, rise and low battery OK");
}
