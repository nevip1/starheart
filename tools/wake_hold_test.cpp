#include "wake_hold.h"
#include <cassert>
int main(){
 WakeHold h;
 for(unsigned t=0;t<2000;t+=50)assert(!h.update(true,t));
 assert(!h.update(false,2000));
 assert(!h.update(true,2050));
 assert(!h.update(true,5000));
 assert(!h.update(false,5010));
 for(unsigned t=0;t<=2000;t+=50)assert(h.update(true,UINT32_MAX-900+t)==(t==2000));
}
