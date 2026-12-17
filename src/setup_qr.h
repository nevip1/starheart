#pragma once
#include <stdint.h>
#include <string.h>

// Fixed-size QR Model 2, version 3-L (29 modules, one RS block).
// Both ASCII setup payloads fit byte mode. No heap or network service needed.
struct SetupQR {
  static constexpr int side=29;
  int8_t pixels[side][side];
  static uint8_t mul(uint8_t a,uint8_t b){
    uint8_t r=0;
    for(;b;b>>=1){
      if(b&1)r^=a;
      a=(a<<1)^((a&128)?0x1d:0);
    }
    return r;
  }
  void target(int cx,int cy,int radius){
    for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++){
      if(cx+x<0||cy+y<0||cx+x>=side||cy+y>=side)continue;
      int dx=x<0?-x:x,dy=y<0?-y:y,d=dx>dy?dx:dy;
      pixels[cy+y][cx+x]=radius==4?(d!=4&&d!=2):(d!=1);
    }
  }
  bool encode(const char* text){
    int len=strlen(text);
    if(len>53)return false;
    uint8_t data[70]={};
    int pos=0;
    auto put=[&](unsigned value,int bits){
      while(bits--){data[pos/8]|=((value>>bits)&1)<<(7-pos%8);pos++;}
    };
    put(4,4);put(len,8);
    for(int i=0;i<len;i++)put(uint8_t(text[i]),8);
    put(0,4);
    for(int i=0;pos<440;i++)put(i%2?0x11:0xec,8);
    // Generator with roots alpha^0 through alpha^14 in GF(256).
    uint8_t poly[16]={1},root=1;
    for(int k=1;k<=15;k++){
      for(int j=k;j>0;j--)poly[j]^=mul(poly[j-1],root);
      root=mul(root,2);
    }
    for(int i=0;i<55;i++){
      uint8_t lead=data[i]^data[55];
      for(int j=0;j<15;j++)data[55+j]=(j==14?0:data[56+j])^mul(lead,poly[j+1]);
    }
    memset(pixels,-1,sizeof pixels);
    for(int i=0;i<side;i++)pixels[6][i]=pixels[i][6]=!(i%2);
    target(3,3,4);target(25,3,4);target(3,25,4);target(22,22,2);
    // Format bits for L, checkerboard mask 0. Skip timing row/column.
    for(int i=0;i<15;i++){
      int bit=(0x77c4>>i)&1;
      if(i<8)pixels[i<6?i:i+1][8]=bit;
      else pixels[8][i==8?7:14-i]=bit;
      if(i<8)pixels[8][28-i]=bit;
      else pixels[14+i][8]=bit;
    }
    pixels[21][8]=1;
    pos=0;bool up=true;
    for(int right=28;right>0;right-=2){
      if(right==6)right--;
      for(int k=0;k<29;k++)for(int j=0;j<2;j++){
        int x=right-j,y=up?28-k:k;
        if(pixels[y][x]!=-1)continue;
        int bit=pos<560?((data[pos/8]>>(7-pos%8))&1):0;
        pixels[y][x]=bit^((x+y)%2==0);pos++;
      }
      up=!up;
    }
    return pos==567;
  }
};
