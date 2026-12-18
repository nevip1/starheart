#pragma once
#include "companion.h"
#include <time.h>

namespace starTime {
constexpr const char* zone="CET-1CEST,M3.5.0/2,M10.5.0/3";
inline bool local(time_t epoch,Calendar &out,int &second){
  tm t{};
  if(!localtime_r(&epoch,&t))return false;
  Calendar v{t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min};
  if(!v.valid())return false;
  out=v;second=t.tm_sec;return true;
}
// An empty RTC after a flat battery is not proof that Christmas is over.
inline bool christmas(const Calendar &c){
  return !c.valid()||c.date()<=20261225;
}
}
