#pragma once
#include <Arduino.h>
#define TFT_BLACK 0
extern int g_rot, g_fbW, g_fbH;
struct TFT_eSPI{ void init(){} void setRotation(int r){ g_rot=r; } void fillScreen(uint32_t){} int width(){return 128;} int height(){return 160;} };
extern uint16_t g_fb[128*160];   // native RGB565, what pushSprite would send
struct TFT_eSprite{
  TFT_eSPI* t; uint16_t buf[128*160]; bool swap=false; int W=128,H=160;
  TFT_eSprite(TFT_eSPI* p):t(p){}
  int width(){return W;} int height(){return H;}
  void setColorDepth(int){} void* createSprite(int w,int h){W=w;H=h;return buf;} void deleteSprite(){} void setSwapBytes(bool b){swap=b;}
  void drawPixel(int32_t x,int32_t y,uint32_t c){ if(x>=0&&y>=0&&x<W&&y<H) buf[y*W+x]=(uint16_t)c; }
  uint16_t readPixel(int32_t x,int32_t y){ return (x>=0&&y>=0&&x<W&&y<H)?buf[y*W+x]:0; }
  void fillRect(int32_t x,int32_t y,int32_t w,int32_t h,uint32_t c){ for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)drawPixel(i,j,c);}
  void drawFastHLine(int32_t x,int32_t y,int32_t w,uint32_t c){ fillRect(x,y,w,1,c);}
  void fillCircle(int32_t cx,int32_t cy,int32_t r,uint32_t c){ for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++) if(x*x+y*y<=r*r) drawPixel(cx+x,cy+y,c);}
  void pushImage(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t* d){ for(int j=0;j<h;j++)for(int i=0;i<w;i++)drawPixel(x+i,y+j,d[j*w+i]); }
  void pushSprite(int,int){ memcpy(g_fb,buf,sizeof g_fb); g_fbW=W; g_fbH=H; }
};
