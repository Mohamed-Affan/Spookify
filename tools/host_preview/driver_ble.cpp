// host preview driver for BuddyBot/home_ble_v1. Build: g++ -std=c++17 -Wall -Wextra -O1 -I. -o driver_ble driver_ble.cpp
#include "Arduino.h"
#include "TFT_eSPI.h"
#include "BLEDevice.h"
uint32_t g_ms=0; int g_touch=0; int g_tone=0; std::string g_serial_in; SerialMock Serial; uint16_t g_fb[128*160]; float g_temp=27.4f, g_humi=58; int g_rot=0, g_fbW=128, g_fbH=160; BLEServer g_ble_server;
#include "../../BuddyBot/home_ble_v1/home_ble_v1.ino"
static void dump(const char* name){ FILE*f=fopen(name,"wb"); fwrite(g_fb,2,128*160,f); fclose(f); }
static void run(uint32_t ms){ uint32_t end=g_ms+ms; while(g_ms<end){ g_ms++; loop(); } }
int main(int argc,char**argv){
  std::string sc = argc>1?argv[1]:"sync";
  g_ms=1000; setup(); run(1500);
  if(sc=="sync"){
    dump("s0_before.raw");                                   // not synced: no date, advertising icon blinks
    g_ble_server.mockConnect(); run(300); dump("s1_connected.raw");
    g_ble_server.svc.ch.mockWrite("2026-12-24 14:10:05"); run(300); dump("s2_synced.raw");
    run(65000); dump("s3_plus_65s.raw");
    g_ble_server.mockDisconnect(); run(900); dump("s4_disconnected.raw");
  } else if(sc=="calendar"){
    struct T{const char* s; const char* wd;} tests[]={{"2026-12-24 12:00:00","thu"},{"2026-02-28 23:59:55","sat"},{"2028-02-29 10:00:00","tue"},{"2026-12-31 23:59:58","thu"},{"2024-01-01 00:00:00","mon"},{"2026-12-27 08:00:00","sun"}};
    for(auto& t:tests){ g_ble_server.svc.ch.mockWrite(t.s); run(100); printf("expect weekday %s\n",t.wd); }
    g_ble_server.svc.ch.mockWrite("2026-12-31 23:59:58"); run(4000); g_serial_in="T0830\n"; run(200);   // midnight rollover then T keeps date
    g_ble_server.svc.ch.mockWrite("2026-02-31 10:00:00"); run(100);       // invalid date
    g_ble_server.svc.ch.mockWrite("garbage"); run(100);
    std::string raw; raw+=(char)(2027&255); raw+=(char)(2027>>8); raw+=(char)3; raw+=(char)14; raw+=(char)9; raw+=(char)26; raw+=(char)53; g_ble_server.svc.ch.mockWrite(raw); run(100);
    g_serial_in="S2026-12-24 14:10:05\n"; run(100);
  }
  return 0;
}
