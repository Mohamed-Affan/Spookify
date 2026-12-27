// host preview driver for BuddyBot/spookify_main (all modes). Build: see README.
#include "Arduino.h"
#include "Wire.h"
#include "TFT_eSPI.h"
#include "DHT.h"
#include "Adafruit_APDS9960.h"
#include "Preferences.h"
#define IMPORT_LEGACY_CAL 1   // the mpu_legacy scenario tests the import code, which is off in the real firmware
uint32_t g_ms=0; int g_touch=0, g_tone=0, g_rot=0, g_fbW=128, g_fbH=160, g_apds_gesture=0; std::string g_serial_in; SerialMock Serial; WireMock Wire;
uint16_t g_fb[128*160]; float g_temp=27.4f, g_humi=58, g_ax=0, g_ay=1, g_az=0; bool g_mpu_present=true; float g_noise=0; int g_mpu_fail_reads=0; uint8_t g_mpu_who=0x68; int g_apds_level=0; uint8_t g_apds_data[32][4]; bool g_apds_hover=false;
#include "../../BuddyBot/spookify_main/spookify_main.ino"
static int fails=0, checks=0, switches=0;
static void dump(const char* name){ char n[96]; snprintf(n,sizeof n,"%s_%dx%d.raw",name,g_fbW,g_fbH); FILE*f=fopen(n,"wb"); fwrite(g_fb,2,128*160,f); fclose(f); }
static void run(uint32_t ms){ static int lastSO=-1; uint32_t end=g_ms+ms; while(g_ms<end){ g_ms++; loop(); if((int)stableOrient!=lastSO){ if(lastSO!=-1) switches++; lastSO=(int)stableOrient; } } }
static void pose(float ax,float ay,float az=0){ g_ax=ax; g_ay=ay; g_az=az; run(1500); }
static void press(uint32_t ms){ g_touch=1; run(ms); g_touch=0; run(120); }
static void cmd(const char* s){ g_serial_in=s; run(80); }
#define CHECK(name,cond) do{ checks++; bool ok_=(cond); if(!ok_) fails++; printf("  [%s] %s\n", ok_?"PASS":"FAIL", name); }while(0)
static float MM[3][3]={{1,0,0},{0,1,0},{0,0,1}};
static void setMount(int id){ static const float A[3][3][3]={ {{1,0,0},{0,1,0},{0,0,1}}, {{0,1,0},{1,0,0},{0,0,-1}}, {{0,-1,0},{1,0,0},{0,0,1}} }; for(int i=0;i<3;i++) for(int j=0;j<3;j++) MM[i][j]=A[id<0?0:id>2?0:id][i][j]; }
static void setPose(float ix,float iy,float iz=0){ g_ax=MM[0][0]*ix+MM[0][1]*iy+MM[0][2]*iz; g_ay=MM[1][0]*ix+MM[1][1]*iy+MM[1][2]*iz; g_az=MM[2][0]*ix+MM[2][1]*iy+MM[2][2]*iz; }
int main(int argc,char**argv){
  std::string sc = argc>1?argv[1]:"modes";
  if(sc!="mpu_boot") remove("prefs_mock.txt");   // a fresh "flash" for every scenario except the reboot test
  g_ms=1000; setup(); run(2000);   // let the first stable pose settle before forcing modes
  if(sc=="modes"){   // nominal axes (no calibration): C0 up -> music, C1 right -> buddy, C2 upside-down -> focus, C3 left -> clock
    run(1500); dump("m0_up"); CHECK("up -> music", (int)mode==1);
    pose(-1,0); dump("m1_right"); CHECK("right-side-down -> buddy", (int)mode==3); CHECK("buddy rotation 0, 128x160", g_rot==0 && gW==128 && gH==160);
    pose(0,1);  dump("m2_up_again"); CHECK("up again -> music", (int)mode==1); CHECK("music rotation 3, 160x128", g_rot==3 && gW==160 && gH==128);
    pose(1,0);  dump("m3_left"); CHECK("left-side-down -> clock", (int)mode==0); CHECK("clock rotation 2, 128x160", g_rot==2 && gW==128 && gH==160);
    pose(0,-1); dump("m4_down"); CHECK("upside-down -> focus", (int)mode==2); CHECK("focus rotation 1 (as in the zip the user flashed), 160x128", g_rot==1 && gW==160 && gH==128);
    pose(0,0,1); run(1000); CHECK("flat on the desk changes nothing", (int)mode==2);
    pose(0,1);  CHECK("back upright -> music", (int)mode==1);
    // a swing must not switch the mode
    g_ax=-1; g_ay=0; run(300); g_ax=-0.2; g_ay=1.4; run(200); g_ax=-1; g_ay=0; run(300); g_ax=0; g_ay=1; run(1500); CHECK("a wobble changes nothing", (int)mode==1);
  } else if(sc=="mpu_init"){
    CHECK("MPU initialised", gImuOk); CHECK("WHO_AM_I read", mpuWho==0x68);
    CHECK("woken, gyro-PLL clock (PWR_MGMT_1 = 0x01)", Wire.regs[0x6B]==0x01); CHECK("DLPF 44 Hz (CONFIG = 0x03)", Wire.regs[0x1A]==0x03);
    CHECK("100 Hz (SMPLRT_DIV = 9)", Wire.regs[0x19]==9); CHECK("+-4 g (ACCEL_CONFIG = 0x08)", Wire.regs[0x1C]==0x08);
    pose(0,1); CHECK("reads 1 g on Y upright (scale ok)", fabsf(gAy-1.0f)<0.02f && fabsf(gAx)<0.02f);
    pose(0,0.5f,0.866f); CHECK("scale ok at 0.5 g", fabsf(gAy-0.5f)<0.02f && fabsf(gAz-0.866f)<0.02f);
    g_mpu_who=0x00; CHECK("WHO_AM_I 0x00 is rejected", !mpuInit()); g_mpu_who=0x68; CHECK("re-init works again", mpuInit());
  } else if(sc=="mpu_cal" || sc=="mpu_boot" || sc=="mpu_dismount"){
    // The sensor is mounted rotated / on the back (argv[2]): 1 = swapped X/Y and Z reversed, 2 = turned 90 degrees in the plane.
    // mpu_cal: calibrate C0..C3 and check the modes. mpu_boot: a fresh start must load the saved values from "flash".
    int mnt = argc>2?atoi(argv[2]):1; setMount(mnt);
    if(sc=="mpu_cal"){
      remove("prefs_mock.txt"); calLoad(); run(100);
      CHECK("nothing calibrated at first", !poseSaved[0] && !poseSaved[1] && !poseSaved[2] && !poseSaved[3]);
      const float P[4][2]={{0,1},{-1,0},{0,-1},{1,0}};   // ideal screen-frame gravity per slot
      for(int i=0;i<4;i++){
        char c[8]; snprintf(c,sizeof c,"C%d\n",i); cmd(c); setPose(P[i][0],P[i][1]); run(IMU_CAL_DELAY_MS-200);   // the user moves the bot during the countdown
        CHECK("still waiting before the delay ends", calState!=CAL_IDLE || i==99);
        run(5000); char w[48]; snprintf(w,sizeof w,"C%d saved",i); CHECK(w, poseSaved[i] && calState==CAL_IDLE);
      }
    } else if(sc=="mpu_boot"){ run(100); CHECK("all four poses loaded from flash", poseSaved[0]&&poseSaved[1]&&poseSaved[2]&&poseSaved[3]); }
    // use every pose, in a shuffled order, a bit off-square (15 degrees forward lean, 10 degrees sideways error)
    struct Q{float x,y,z; int mode; const char* n;} q[]={ {0,1,0,1,"upright"},{-1,0,0,3,"right-side-down"},{0,-1,0,2,"upside-down"},{1,0,0,0,"left-side-down"},
                                                           {0,-1,0,2,"upside-down (again)"},{0,1,0,1,"upright (again)"},{1,0,0,0,"left-side-down (again)"},{-1,0,0,3,"right-side-down (again)"} };
    for(auto& t:q){ setPose(t.x,t.y,t.z); run(1800); char w[64]; snprintf(w,sizeof w,"%s -> %s",t.n,MODE_NAME[t.mode]); CHECK(w,(int)mode==t.mode); }
    float c15=cosf(15*3.14159f/180), s15=sinf(15*3.14159f/180);
    setPose(0,c15,s15); run(300); setPose(-c15*0.98f,0.17f,s15); run(1800); CHECK("right pose with a forward lean and 10 deg error still buddy", (int)mode==3);
    setPose(0,1,0); run(1800); CHECK("and upright again -> music", (int)mode==1);
  } else if(sc=="apds_swipe"){     // the swipe reader must never block, and must still read a real swipe
    cmd("M1\n"); run(500); int t0=music::trackIdx;
    auto swipe=[&](int firstUD, int secondUD){ g_apds_level=2; g_apds_data[0][0]=firstUD>0?100:20; g_apds_data[0][1]=firstUD>0?20:100; g_apds_data[0][2]=g_apds_data[0][3]=128;
                                               g_apds_data[1][0]=secondUD>0?100:20; g_apds_data[1][1]=secondUD>0?20:100; g_apds_data[1][2]=g_apds_data[1][3]=128; };
    g_apds_hover=true; uint32_t m0=g_ms; run(4000);
    CHECK("endless hovering: loop keeps running at 25 fps (no blocking)", g_ms-m0>=3990 && g_ms-m0<=4100);
    CHECK("endless hovering triggers no action", music::trackIdx==t0 && music::playing);
    g_apds_hover=false; g_apds_level=0; run(1500);
    swipe(+1,-1); run(200); CHECK("a real UP swipe (down-then-up samples) -> next track", music::trackIdx==(t0+1)%music::NTRACKS);
    swipe(+1,-1); run(200); CHECK("a second swipe inside the 0.5 s cooldown is ignored", music::trackIdx==(t0+1)%music::NTRACKS);
    run(700); swipe(+1,-1); run(200); CHECK("after the cooldown a swipe works again", music::trackIdx==(t0+2)%music::NTRACKS);
    g_apds_level=1; g_apds_data[0][0]=100; g_apds_data[0][1]=20; g_apds_data[0][2]=g_apds_data[0][3]=128; run(200);
    CHECK("half a swipe (one sample, no opposite) does nothing", music::trackIdx==(t0+2)%music::NTRACKS);
    cmd("M0\n"); run(300); g_apds_level=2; swipe(+1,-1); run(300); CHECK("swipes are ignored outside Music mode", music::trackIdx==(t0+2)%music::NTRACKS);
  } else if(sc=="mpu_legacy"){
    // a bot calibrated by the earlier `chatgpt`-branch firmware (NVS "spookify"/"imuCal") must keep its calibration; CX / c wipe it for good
    LegacyCal L; memset(&L,0,sizeof L); L.magic=LEGACY_CAL_MAGIC; L.mask=0x0F;
    const float R[4][3]={{0,0.98f,0.2f},{-0.97f,0.05f,0.2f},{0,-0.99f,0.1f},{0.98f,0,0.15f}};
    for(int i=0;i<4;i++){ float l=sqrtf(R[i][0]*R[i][0]+R[i][1]*R[i][1]+R[i][2]*R[i][2]); L.pose[i]={R[i][0]/l,R[i][1]/l,R[i][2]/l}; }
    { Preferences w; w.begin("spookify"); w.putBytes("imuCal",&L,sizeof L); w.end(); }
    calLoad(); run(100);
    CHECK("old blob imported: all four poses", poseSaved[0]&&poseSaved[1]&&poseSaved[2]&&poseSaved[3]);
    CHECK("imported vector is unit length and matches", fabsf(len3(poseRef[1])-1)<0.001f && poseRef[1].x<-0.9f);
    { Preferences r; r.begin("spkimu2"); CHECK("copied into the new store", r.getUChar("ver",0)==1 && r.getBool("v2",false)); r.end(); }
    { Preferences r; r.begin("spookify"); CHECK("old blob left in place", r.getBytes("imuCal",&L,sizeof L)==sizeof L); r.end(); }
    setPose(R[1][0],R[1][1],R[1][2]); run(2500); CHECK("imported right pose -> buddy", (int)mode==3);
    calLoad(); CHECK("a second boot still has all four", poseSaved[0]&&poseSaved[1]&&poseSaved[2]&&poseSaved[3]);
    cmd("c"); run(100); CHECK("c clears the calibration", !poseSaved[0]&&!poseSaved[1]&&!poseSaved[2]&&!poseSaved[3]);
    calLoad(); CHECK("and it does not come back at boot (old blob wiped too)", !poseSaved[0]&&!poseSaved[1]&&!poseSaved[2]&&!poseSaved[3]);
    L.mask=0x05; { Preferences w; w.begin("spookify"); w.putBytes("imuCal",&L,sizeof L); w.end(); }
    calLoad(); CHECK("partial old blob: only C0 and C2 imported", poseSaved[0]&&!poseSaved[1]&&poseSaved[2]&&!poseSaved[3]);
    L.magic=0x1234; L.mask=0x0F; { Preferences w; w.begin("spkimu2"); w.clear(); w.end(); } { Preferences w; w.begin("spookify"); w.putBytes("imuCal",&L,sizeof L); w.end(); }
    calLoad(); CHECK("a blob with the wrong magic is ignored", !poseSaved[0]&&!poseSaved[1]&&!poseSaved[2]&&!poseSaved[3]);
    cmd("CX"); run(100); CHECK("CX still works", !poseSaved[0]);
  } else if(sc=="mpu_calfail"){
    remove("prefs_mock.txt"); calLoad(); run(100);
    cmd("C0\n"); setPose(0,1); run(IMU_CAL_DELAY_MS+100);                          // movement while measuring
    for(int k=0;k<12;k++){ g_ax=(k%2)?0.6f:0.0f; g_ay=(k%2)?0.8f:1.0f; run(120); } g_ax=0; g_ay=1; run(1500);
    CHECK("moving during measuring is rejected", !poseSaved[0] && calState==CAL_IDLE);
    cmd("C0\n"); g_ax=1.7f; g_ay=0; run(IMU_CAL_DELAY_MS+3000); CHECK("1.7 g (not gravity) is rejected", !poseSaved[0] && calState==CAL_IDLE); g_ax=0; g_ay=1;
    cmd("C0\n"); setPose(0,1); run(IMU_CAL_DELAY_MS+3000); CHECK("a good C0 is accepted", poseSaved[0]);
    cmd("C1\n"); setPose(0,1); run(IMU_CAL_DELAY_MS+3000); CHECK("C1 in the same pose as C0 is rejected", !poseSaved[1] && poseSaved[0]);
    cmd("C1\n"); setPose(-1,0); run(IMU_CAL_DELAY_MS+3000); CHECK("a proper C1 is accepted", poseSaved[1]);
    cmd("C1\n"); run(500); cmd("C2\n"); setPose(0,-1); run(IMU_CAL_DELAY_MS+3000); CHECK("a new C command replaces a running one", poseSaved[2]);
    cmd("CX\n"); run(100); CHECK("CX clears everything", !poseSaved[0]&&!poseSaved[1]&&!poseSaved[2]&&!poseSaved[3]);
    g_mpu_present=false; run(1500); cmd("C0\n"); run(100); CHECK("no calibration without a working sensor", calState==CAL_IDLE);
    cmd("C9\n"); cmd("C\n"); cmd("C?\n"); CHECK("bad C commands are harmless", calState==CAL_IDLE);
  } else if(sc=="mpu_noise"){
    remove("prefs_mock.txt"); calLoad(); g_noise=0.06f; setPose(0,1); run(2500); int sw0=switches;
    run(20000); CHECK("20 s of heavy noise: no switch", switches==sw0 && (int)mode==1);
    // carried around: +-0.5 g at 3 Hz, then a shake
    uint32_t end=g_ms+6000; while(g_ms<end){ g_ax=0.5f*sinf(g_ms*0.019f); g_ay=1+0.5f*cosf(g_ms*0.019f); run(5); } setPose(0,1); run(2500);
    CHECK("carried / swung around: no switch", switches==sw0 && (int)mode==1);
    // a deliberate quarter turn taking 1.2 s must switch exactly once, with no flicker through other modes
    int s1=switches; for(int k=0;k<=120;k++){ float a=k/120.0f*1.5708f; g_ax=-sinf(a); g_ay=cosf(a); run(10); } run(2500);
    CHECK("slow quarter turn -> buddy, one switch", (int)mode==3 && switches==s1+1);
    // a 180 degree turn from right-side-down to left-side-down, passing through upside-down in 1.5 s
    s1=switches; for(int k=0;k<=150;k++){ float a=1.5708f+k/150.0f*3.14159f; g_ax=-sinf(a); g_ay=cosf(a); run(10); } run(2500);
    CHECK("half turn to the opposite side (right -> left) -> clock, one switch, no flicker through music/focus", (int)mode==0 && switches==s1+1);
  } else if(sc=="mpu_hyst"){
    remove("prefs_mock.txt"); calLoad(); g_noise=0.02f; setPose(0,1); run(2500); int sw0=switches;
    // hover around 45 degrees between upright and right-side-down, with +-6 degree jitter: no pose change
    uint32_t end=g_ms+15000; while(g_ms<end){ float a=(45+((rand()%13)-6))*3.14159f/180; g_ax=-sinf(a); g_ay=cosf(a); run(60); }
    CHECK("hovering near 45 degrees does not flip modes", switches==sw0 && (int)mode==1);
    // lean to 36 degrees (still upright by hysteresis), then to 80 degrees (music)
    float a=36*3.14159f/180; setPose(-sinf(a),cosf(a)); run(2000); CHECK("36 degrees: still music", (int)mode==1);
    a=80*3.14159f/180; setPose(-sinf(a),cosf(a)); run(2000); CHECK("80 degrees: buddy", (int)mode==3);
    a=52*3.14159f/180; setPose(-sinf(a),cosf(a)); run(2000); CHECK("52 degrees from upright (38 from right): stays buddy", (int)mode==3);
  } else if(sc=="serial_cmds"){   // every pre-existing serial command still works
    remove("prefs_mock.txt"); calLoad();
    cmd("M1\n"); CHECK("M1 forces music", (int)mode==1); cmd("M3\n"); CHECK("M3 forces buddy", (int)mode==3); cmd("M0\n"); CHECK("M0 forces clock", (int)mode==0);
    cmd("F30\n"); CHECK("F30 sets focus minutes", focus::totalMin==30); cmd("F25\n");
    cmd("T0830\n"); run(50);
    cmd("M1\n"); cmd("n"); cmd("p"); cmd(" "); CHECK("n p space accepted in music", (int)mode==1);
    bool m0=gMuted; cmd("m"); CHECK("m toggles mute", gMuted!=m0); cmd("m");
    int r0=rotRight, l0=rotLeft; cmd("M0\n"); cmd("r"); CHECK("r swaps the landscape rotations", rotRight==l0 && rotLeft==r0); cmd("r");
    bool ix=imuInvX; cmd("x"); CHECK("x flips X", imuInvX!=ix); cmd("x"); bool iy=imuInvY; cmd("y"); CHECK("y flips Y", imuInvY!=iy); cmd("y"); bool sw=imuSwap; cmd("s"); CHECK("s swaps XY", imuSwap!=sw); cmd("s");
    cmd("h"); cmd("o"); CHECK("o turns the stream on", imuDebug); run(1200); cmd("o"); CHECK("o turns it off", !imuDebug);
    cmd("C?\n"); CHECK("C? prints status without side effects", calState==CAL_IDLE);
    cmd("d"); CHECK("d turns the stats line on", statsOn); run(2500); cmd("d"); CHECK("d turns it off again", !statsOn);
    cmd("M1\n"); run(200); cmd("i"); run(200); CHECK("i re-initialises the TFT and keeps the mode (music, rotation 3, 160x128)", (int)mode==1 && g_rot==3 && gW==160 && gH==128);
  } else if(sc=="mpu_recover"){
    remove("prefs_mock.txt"); calLoad(); setPose(0,1); run(2000); CHECK("working at first", gImuOk);
    g_mpu_present=false; run(1500); CHECK("cable pulled: reported not working", !gImuOk);
    setPose(-1,0); run(2000); CHECK("no mode change while the sensor is gone", (int)mode==1);
    Wire.powerOn(); g_mpu_present=true; run(3500); CHECK("sensor back: re-initialised", gImuOk && Wire.regs[0x1C]==0x08);
    run(2500); CHECK("and the pose works again (right-side-down -> buddy)", (int)mode==3);
    g_mpu_fail_reads=3; run(300); CHECK("3 failed reads in a row are ignored", gImuOk);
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
  if(checks) printf("%s: %d checks, %d failed\n", sc.c_str(), checks, fails);
  return fails?1:0;
}
