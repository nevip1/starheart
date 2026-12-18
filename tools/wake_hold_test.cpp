#include "wake_hold.h"
#include <cassert>
#include "star_time.h"
#include <cstdlib>
int main(){
 WakeHold h;
 for(unsigned t=0;t<2000;t+=50)assert(!h.update(true,t));
 assert(!h.update(false,2000));
 assert(!h.update(true,2050));
 assert(!h.update(true,5000));
 assert(!h.update(false,5010));
 for(unsigned t=0;t<=2000;t+=50)assert(h.update(true,UINT32_MAX-900+t)==(t==2000));
 CableWake cable;
 for(int i=0;i<16;++i)assert(!cable.update(3790+i%3));
 assert(!cable.update(4100)&&!cable.update(3790));
 assert(!cable.update(3910)&&!cable.update(3910)&&cable.update(3910));
 CableWake already;
 for(int i=0;i<100;++i)assert(!already.update(4200));
 setenv("TZ",starTime::zone,1);tzset();
 Calendar c;int sec=0;
 assert(!starTime::local(0,c,sec));
 assert(starTime::local(1774745999,c,sec)&&c.hour==1&&c.minute==59&&sec==59);
 assert(starTime::local(1774746000,c,sec)&&c.hour==3&&sec==0);
 assert(starTime::local(1792889999,c,sec)&&c.hour==2&&c.minute==59);
 assert(starTime::local(1792890000,c,sec)&&c.hour==2&&c.minute==0);
 assert(starTime::christmas(Calendar{}));
 assert(starTime::christmas(Calendar{2026,12,25,23,59}));
 assert(!starTime::christmas(Calendar{2026,12,26,0,0}));
 assert(!starTime::christmas(Calendar{2027,1,1,0,0}));
}
