// host preview driver for BuddyBot/spookify_main (all modes). Build: see README.
#include "Arduino.h"
#include "Wire.h"
#include "TFT_eSPI.h"
#include "DHT.h"
#include "Adafruit_APDS9960.h"
uint32_t g_ms=0; int g_touch=0, g_tone=0, g_rot=0, g_fbW=128, g_fbH=160, g_apds_gesture=0; std::string g_serial_in; SerialMock Serial; WireMock Wire;
uint16_t g_fb[128*160]; float g_temp=27.4f, g_humi=58, g_ax=0, g_ay=1, g_az=0; bool g_mpu_present=true;
#include "../../BuddyBot/spookify_main/spookify_main.ino"
static void dump(const char* name){ char n[96]; snprintf(n,sizeof n,"%s_%dx%d.raw",name,g_fbW,g_fbH); FILE*f=fopen(n,"wb"); fwrite(g_fb,2,128*160,f); fclose(f); }
static void run(uint32_t ms){ uint32_t end=g_ms+ms; while(g_ms<end){ g_ms++; loop(); } }
static void pose(float ax,float ay,float az=0){ g_ax=ax; g_ay=ay; g_az=az; run(1500); }
static void press(uint32_t ms){ g_touch=1; run(ms); g_touch=0; run(120); }
static void cmd(const char* s){ g_serial_in=s; run(80); }
int main(int argc,char**argv){
  std::string sc = argc>1?argv[1]:"modes";
  g_ms=1000; setup(); run(2000);   // let the first stable pose settle before forcing modes
  if(sc=="modes"){
    run(1500); dump("m0_up");
    pose(-1,0); dump("m1_right");                 // turned right -> music
    pose(0,1);  dump("m2_up_again");              // upright -> clock
    pose(1,0);  dump("m3_left");                  // turned left -> focus
    pose(0,-1); dump("m4_down");                  // upside-down -> buddy
    pose(0,0,1); run(1000); printf("flat on desk: mode=%d (expect 3 = unchanged)\n",(int)mode);
    pose(0,1);  printf("back upright: mode=%d (expect 0)\n",(int)mode);
    // a swing must not switch the mode
    g_ax=-1; g_ay=0; run(300); g_ax=-0.2; g_ay=1.4; run(200); g_ax=-1; g_ay=0; run(300); g_ax=0; g_ay=1; run(1500); printf("after a wobble: mode=%d (expect 0)\n",(int)mode);
  } else if(sc=="nompu"){
    g_mpu_present=false; run(1500); cmd("M3\n"); run(500); printf("no MPU, forced buddy: mode=%d\n",(int)mode); dump("nompu_buddy");
  } else if(sc=="buddy"){
    cmd("M3\n"); run(5000); dump("b0_greet");
    press(150); run(600); dump("b1_tap");
    for(int i=0;i<6;i++){ press(80); }
    run(500); dump("b2_spam");
    g_touch=1; run(2200); dump("b3_pet"); g_touch=0; run(900); dump("b4_after_pet");
    g_ax=1.9; run(160); g_ax=0; run(900); dump("b5_dizzy"); run(3500); dump("b6_after_dizzy");
    g_temp=34; run(8000); dump("b7_hot"); g_temp=26; run(11000); dump("b8_cool");
    run(50000); dump("b9_sleepy"); run(60000); dump("b10_sleep"); press(100); run(400); dump("b11_woken");
    g_az=-1; g_ay=0; g_ax=0; run(4000); dump("b12_facedown");
    g_az=0; g_ay=1; run(2500);
  } else if(sc=="focus"){
    cmd("M2\n"); run(600); dump("f0_idle");
    press(120); run(5000); dump("f1_running");
    press(120); run(300); dump("f2_paused");
    g_touch=1; run(1000); g_touch=0; run(300); dump("f3_reset");
    press(100); run(150); press(100); run(700); dump("f4_stopwatch"); printf("kind after double tap: %d (expect 1)\n",(int)focus::kind);
    press(100); run(7000); dump("f5_watch_7s");
    press(100); run(150); press(100); run(700);                       // back to focus
    cmd("F1\n"); press(100); run(30000); cmd("M0\n"); run(200);       // 1-minute countdown, wander off to the clock
    run(31000); printf("timer done while on clock: done=%d running=%d\n",(int)focus::done,(int)focus::running);
    cmd("M2\n"); run(300); dump("f6_done_a"); run(130); dump("f6_done_b");
    press(100); run(700); printf("after tap: done=%d\n",(int)focus::done);
  } else if(sc=="music"){
    cmd("M1\n"); run(4000); dump("u0_play");
    g_apds_gesture=APDS9960_UP; run(300); g_apds_gesture=APDS9960_DOWN; run(300); g_apds_gesture=APDS9960_LEFT; run(300); dump("u1_after_gestures");
    press(100); run(700); dump("u2_paused");
  } else if(sc=="home"){
    run(1500); dump("h0_home"); g_humi=71; g_temp=31; run(3500); dump("h1_home_71");
    press(120); run(300); dump("h2_tap");
  }
  return 0;
}
