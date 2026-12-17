#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <algorithm>
using std::max; using std::min;
struct SerialT{template<class...A>void printf(const char*f,A...a){::printf(f,a...);} void println(const char*s){puts(s);}};
extern SerialT Serial;
inline void delay(int){}
inline uint32_t millis(){return 0;}
