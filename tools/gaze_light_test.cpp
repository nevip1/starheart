#include "gaze_light.h"
#include <cassert>
#include <cstring>
int main(){
  GazeLight g;
  uint16_t row[466],split[932];
  for(int n=-110;n<=110;n++){
    g.update(n/100.f,1,0x11d5);
    assert(g.area.y1<466&&g.area.y0>=0);
    for(int y=g.area.y0;y<=g.area.y1;y++){
      memset(row,0,sizeof row);memset(split,0,sizeof split);
      row[g.center]=split[2*g.center]=0xffff;
      g.overlay(y,0,465,row,1);
      for(int x=0;x<466;x+=2)g.overlay(y,x,x+1,split+x*2,2);
      for(int x=0;x<466;x++)assert(row[x]==split[x*2]);
      assert(row[g.center]==0xffff);
    }
  }
  assert(g.center==338);
  assert(!g.update(1,1,0x11d5));
  assert(g.update(-1,1,0xf800)&&g.center==128);
  assert(g.update(0,0,0)&&g.area.empty());
}
