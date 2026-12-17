#pragma once
#include "motions.h"
#include <stdio.h>
#include <string.h>
// One bounded, non-executable clip. Never stream from SD during rendering.
struct Pack {
  animation::Key keys[48]={};
  unsigned count=0;
  bool load(FILE *f){
    Pack temp;
    char line[96],extra;
    if(!f||!fgets(line,sizeof line,f)||strncmp(line,"STARHEART1",10)||strspn(line+10,"\r\n")!=strlen(line+10))return false;
    while(fgets(line,sizeof line,f)){
      int ms,x,y,size,top,bottom;
      if(temp.count==48||sscanf(line,"%5d,%4d,%4d,%3d,%3d,%3d %c",&ms,&x,&y,&size,&top,&bottom,&extra)!=6||
         ms>12000||(temp.count?ms<temp.keys[temp.count-1].ms+50:ms!=0)||
         x< -100||x>100||y< -100||y>100||size<55||size>125||top<0||top>80||bottom<0||bottom>50||top+bottom>90)return false;
      temp.keys[temp.count++]={uint16_t(ms),int8_t(x),int8_t(y),uint8_t(size),uint8_t(top),uint8_t(bottom)};
    }
    if(ferror(f)||temp.count<3)return false;
    *this=temp;return true;
  }
  bool sample(float time,Pose &p)const{return animation::sample({keys,count},time,p);}
};
