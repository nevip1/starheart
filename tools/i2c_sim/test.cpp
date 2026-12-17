// Compile with g++ -Itools/i2c_sim -Iinclude -Isrc tools/i2c_sim/test.cpp
#include <cassert>
#include "../../src/inputs.cpp"
int main(){
  using namespace sensors;
  clockMs=0xfffff900u; // retry times cross millis() wrap
  Wire.touch=false;begin();
  assert(motion.online&&!panel.online);
  while(panel.streak<6){clockMs=panel.retry;service();}
  uint32_t dueAt=panel.retry;
  assert(dueAt-clockMs==30000);
  for(int n=0;n<29;++n){
    clockMs+=1000;touchEdge();service();
    assert(panel.retry==dueAt&&!Wire.ends&&Wire.reads==0);
  }
  clockMs+=500;Wire.touch=true;touchEdge();service();
  assert(panel.online&&motion.online);
  int16_t x,y;
  touch::read(x,y);assert(!panel.streak);
  Wire.readFails=true;touchEdge();assert(touch::read(x,y)==touch::State::Error);
  while(panel.streak<6){clockMs=panel.retry;service();}
  int reads=Wire.reads;
  for(int n=0;n<29;++n){clockMs+=1000;touchEdge();service();}
  assert(!Wire.ends&&Wire.reads==reads);
  Wire.readFails=false;clockMs=panel.retry;service();assert(panel.online);
  stuck=true;failed(panel);dueAt=panel.retry;service();
  assert(Wire.ends==1&&!stuck&&clocks==5&&panel.retry==dueAt);
  clockMs=dueAt;service();assert(motion.online&&panel.online);
  puts("I2C isolation, NACK, IRQ, stale transfer, rollover and bus clear OK");
}
