#include "Arduino.h"
#include "TFT_eSPI.h"
uint32_t g_ms=0; int g_touch=0; int g_tone=0; std::string g_serial_in; SerialMock Serial; uint16_t g_fb[128*160]; float g_temp=27.4f, g_humi=58; int g_rot=0, g_fbW=128, g_fbH=160;
#include "../../BuddyBot/home_screen_v1/home_screen_v1.ino"
static void dump(const char* name){ FILE*f=fopen(name,"wb"); fwrite(g_fb,2,128*160,f); fclose(f); }
static void run(uint32_t ms){ uint32_t end=g_ms+ms; while(g_ms<end){ g_ms++; loop(); } }
int main(int argc,char**argv){
  // usage: driver <scenario>
  std::string sc = argc>1?argv[1]:"frames";
  g_ms=1000; setup();
  if(sc=="frames"){
    const char* times[]={"T0230","T0830","T1330","T1830","T1945","T2200","T0600","T2100"};
    for(int i=0;i<8;i++){
      g_serial_in=std::string(times[i])+"\n"; run(14000);
      char n[64]; snprintf(n,sizeof n,"frame_%d_%s.raw",i,times[i]+1); dump(n);
      if(i==5){ run(300); dump("frame_5b_2200.raw"); }
    }
  } else if(sc=="touch"){
    g_serial_in="T1000\n"; run(3000);
    g_touch=1; run(1300); g_touch=0; run(500);          // hold -> next period (12:00)
    g_touch=1; run(200); g_touch=0; run(300); dump("tap.raw");   // short tap -> hop + heart
  } else if(sc=="day"){   // sweep a whole day, one frame per 40 minutes
    for(int m=0;m<24*60;m+=40){ char b[16]; snprintf(b,sizeof b,"T%02d%02d\n",m/60,m%60); g_serial_in=b; run(2500); char n[64]; snprintf(n,sizeof n,"day_%04d.raw",m); dump(n);} 
  }
  if(sc=="spark"){ g_serial_in="T2200\n"; run(2000); int hits=0, frames=0; for(int i=0;i<60;i++){ run(40); frames++; uint16_t want=((255>>3)<<11)|((232>>2)<<5)|(120>>3); int c=0; for(int k=0;k<128*160;k++) if(g_fb[k]==want) c++; if(c) hits++; } printf("sparkle frames %d of %d\n",hits,frames); }
  return 0;
}
