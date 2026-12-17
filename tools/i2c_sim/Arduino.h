#pragma once
#include <cstdio>
#include <cstdint>
#define ARDUINO_ISR_ATTR
enum {LOW=0,HIGH=1,INPUT_PULLUP,OUTPUT_OPEN_DRAIN,FALLING};
uint32_t clockMs=0;
uint32_t millis(){return clockMs;}
bool stuck=false;
int clocks=0;
void pinMode(int,int){}
void delayMicroseconds(int){}
int digitalRead(int pin){return !(stuck&&pin==47);}
void digitalWrite(int pin,int v){if(stuck&&pin==48&&v&&++clocks==5)stuck=false;}
int digitalPinToInterrupt(int pin){return pin;}
void attachInterrupt(int,void(*)(),int){}
void ledcAttach(int,int,int){}
void ledcWrite(int,int){}
struct Log{void println(const char*){} template<class... A>void printf(const char*,A...){}}Serial;
