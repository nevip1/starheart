#include "setup_qr.h"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
  SetupQR q;
  assert(!q.encode("000000000000000000000000000000000000000000000000000000"));
  assert(q.encode(argc==2?argv[1]:"WIFI:T:WPA;S:STARHEART1234;P:123456ABCDEF;;"));
  for(auto& row:q.pixels)for(auto x:row){assert(x==0||x==1);putchar('0'+x);}
}
