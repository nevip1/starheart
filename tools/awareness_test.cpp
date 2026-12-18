#include "awareness.h"
#include <cassert>
#include <cstdio>
int main(){
 EnergyOptions o;RadarSense r;
 auto report=[&](uint32_t t,int cm){
   uint8_t bytes[]={110,uint8_t(cm?2:0),uint8_t(cm),uint8_t(cm>>8),98};
   for(auto b:bytes)r.feed(b,t,o);
 };
 r.feed(5,0,o);report(5,150);assert(!r.nearby);
 report(610,150);assert(r.nearby&&r.visits==1);
 report(720,215);assert(r.nearby);
 report(1000,0);report(6001,0);assert(!r.nearby);
 report(6500,110);report(7500,110);assert(r.visits==2);
 r.expire(16000);assert(!r.valid&&!r.nearby);
 report(UINT32_MAX-400,82);report(350,82);assert(r.nearby);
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
