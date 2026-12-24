#include "Arduino.h"
#include "TFT_eSPI.h"
uint32_t g_ms=0; int g_touch=0; int g_tone=0; std::string g_serial_in; SerialMock Serial; uint16_t g_fb[128*160]; float g_temp=27.4f, g_humi=58; int g_rot=0, g_fbW=128, g_fbH=160;
#include "../../BuddyBot/song_testv1/song_testv1.ino"
static void dump(const char* name){ FILE*f=fopen(name,"wb"); fwrite(g_fb,2,128*160,f); fclose(f); }
static void run(uint32_t ms){ uint32_t end=g_ms+ms; while(g_ms<end){ g_ms++; loop(); } }
int main(int argc,char**argv){
  std::string sc = argc>1?argv[1]:"beat";
  g_ms=1000; setup();
  if(sc=="beat"){            // 8 frames across one beat (120 bpm = 500 ms) a few beats in
    run(6000);
    for(int i=0;i<8;i++){ char n[64]; snprintf(n,sizeof n,"beat_%d.raw",i); dump(n); run(62); }
  } else if(sc=="lyrics"){   // different moments of track 1
    uint32_t t0=g_ms; const uint32_t at[]={500,3000,7500,12000,19500,31000};
    for(int i=0;i<6;i++){ while(g_ms<t0+at[i]) run(40); char n[64]; snprintf(n,sizeof n,"lyrics_%d.raw",i); dump(n); }
  } else if(sc=="controls"){ // tap = pause, tap = play, double tap = back, hold = next
    run(8000);
    g_touch=1; run(150); g_touch=0; run(700); dump("ctl_0_paused.raw"); printf("tone while paused: %d\n", g_tone);
    g_touch=1; run(150); g_touch=0; run(700); dump("ctl_1_playing.raw");
    g_touch=1; run(100); g_touch=0; run(150); g_touch=1; run(100); g_touch=0; run(300); dump("ctl_2_back.raw");
    g_touch=1; run(900); g_touch=0; run(100); dump("ctl_3_next.raw");
    g_serial_in="n"; run(200); g_serial_in="p"; run(200); g_serial_in="p"; run(200);
  } else if(sc=="bars"){     // bar height stats over 10 s: should move, stay in 1..19
    run(1000); float mn=99,mx=0; int changes=0; float last=barH[0];
    for(int i=0;i<250;i++){ run(40); for(int b=0;b<25;b++){ if(barH[b]<mn)mn=barH[b]; if(barH[b]>mx)mx=barH[b]; } if((int)barH[0]!=(int)last){changes++; last=barH[0];} }
    printf("bar min %.1f max %.1f, bar0 changed %d times in 250 frames\n",mn,mx,changes);
  }
  return 0;
}
