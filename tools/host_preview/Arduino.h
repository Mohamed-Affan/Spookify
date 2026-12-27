#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <algorithm>
using std::min; using std::max;
#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t*)(a))
#define HIGH 1
#define LOW 0
#define INPUT 0
#ifndef PI
#define PI 3.1415926535f
#endif
#define pgm_read_word(a) (*(const uint16_t*)(a))
inline void ledcSetup(int,int,int){} inline void ledcAttachPin(int,int){}
extern int g_tone; inline void ledcWriteTone(int,int f){ g_tone=f; }
extern uint32_t g_ms; extern int g_touch; extern std::string g_serial_in;
inline uint32_t millis(){return g_ms;}
inline uint32_t micros(){return g_ms*1000u;}
struct EspMock { uint32_t getFreeHeap(){return 180000;} uint32_t getMinFreeHeap(){return 170000;} };
inline EspMock ESP;
inline void delay(uint32_t){}
inline void pinMode(int,int){}
inline int digitalRead(int){return g_touch;}
inline long random(long mx){return mx<=0?0:rand()%mx;}
inline long random(long a,long b){return b<=a?a:a+rand()%(b-a);}
inline void randomSeed(unsigned long s){srand((unsigned)s);}
struct SerialMock{
  void begin(int){} void println(const char*s){printf("[serial] %s\n",s);}
  template<typename... A> void printf(const char*f,A... a){ ::printf("[serial] "); ::printf(f,a...);}
  int available(){return (int)g_serial_in.size();}
  int read(){int c=g_serial_in[0]; g_serial_in.erase(0,1); return c;}
};
extern SerialMock Serial;
