// =============================================================================
//  Spookify main  (ESP32 Dev Module + 1.8" ST7735 + MPU6050 + DHT11 + APDS-9960 + TTP223 + buzzer)
//
//  Turn the bot and it changes mode (the MPU6050 measures which side is down):
//
//      upright .............. CLOCK   time, room temperature + humidity, Mimikyu walking on the scenery (portrait)
//      turned right 90 deg .. MUSIC   fake song: dancing Mimikyu with headphones, equalizer, lyrics (landscape)
//      upside-down .......... FOCUS   orange digital clock: 25:00 countdown or stopwatch (landscape)
//      fourth calibrated side  BUDDY   big Mimikyu that talks: tap, pet, shake, heat, sleep (portrait)
//
//  Each screen is drawn the right way up for that pose. A pose must hold for 0.7 s before the mode switches, so
//  bumps and shakes don't switch it. Laying the bot flat does nothing.
//
//  Touch (TTP223), per mode  - see the header of each *_mode.h for the full list
//      CLOCK   tap = hop + heart, hold 1 s = jump to next time-of-day (demo)
//      MUSIC   tap = play/pause, double tap = back, hold 0.8 s = next      (APDS-9960 swipes do the same)
//      FOCUS   tap = start/pause, double tap = focus <-> stopwatch, hold = reset / next preset
//      BUDDY   tap = poke, hold = pet
//
//  Serial (115200, line ending "Newline"):  h = help.  T0830 = set the time, F30 = focus length, M0..M3 = force a mode.
//  Mode rotations and layouts updated after TFT hardware testing; verify each mode on the assembled device.
//
//  Libraries: TFT_eSPI (User_Setup.h as in the README), "DHT sensor library" (Adafruit), "Adafruit APDS9960 Library".
//  The older sketches (home_screen_v1, song_testv1, mimikyu_buddy) are untouched and still work on their own.
// =============================================================================
#include <Wire.h>
#include <TFT_eSPI.h>
#include <DHT.h>
#include <Adafruit_APDS9960.h>
#include <math.h>
#include <Preferences.h>

#include "common.h"
#include "home_assets.h"
#include "song_assets.h"
#include "focus_assets.h"
#include "buddy_assets.h"

namespace home  {
#include "home_mode.h"
}
namespace music {
#include "music_mode.h"
}
namespace focus {
#include "focus_mode.h"
}
namespace buddy {
#include "buddy_mode.h"
}

// ---------------------------------------------------------------- modes and poses
enum Mode : uint8_t { M_HOME, M_MUSIC, M_FOCUS, M_BUDDY };
enum Orient : uint8_t { O_NONE, O_UP, O_RIGHT, O_DOWN, O_LEFT };
static const char* const MODE_NAME[] = {"clock", "music", "focus", "buddy"};
static Mode   mode = M_HOME;
static Orient stableOrient = O_NONE;
static int    rotRight = ROT_TILT_RIGHT, rotLeft = ROT_TILT_LEFT;
static bool imuDebug = false, apdsOk = false;
static Preferences imuPrefs;
static const uint32_t IMU_CAL_MAGIC = 0x53504F4F;
struct ImuVec { float x, y, z; };
struct ImuCalibration { uint32_t magic; uint8_t mask; ImuVec pose[4]; };
static const ImuVec IMU_DEFAULT_POSES[4] = {{0,1,0},{-1,0,0},{0,-1,0},{1,0,0}};
static ImuCalibration imuCal = {IMU_CAL_MAGIC, 0, {{0,1,0},{-1,0,0},{0,-1,0},{1,0,0}}};
static bool imuCalibrated() { return imuCal.mask == 0x0F; }

static int rotationFor(Mode m) { return m == M_HOME ? 2 : m == M_MUSIC ? rotRight : m == M_FOCUS ? rotLeft : 2; }
// Display layout: Clock portrait flipped 180; Music landscape; Focus landscape (as in main branch); Buddy portrait flipped 180. C2/down -> Focus; C3/left -> Buddy.
static Mode modeFor(Orient o) { return o == O_RIGHT ? M_MUSIC : o == O_DOWN ? M_FOCUS : o == O_LEFT ? M_BUDDY : M_HOME; }

static void startMode(Mode m, uint32_t now) {
  if (mode == M_MUSIC && m != M_MUSIC) music::leave();
  if (mode == M_BUDDY && m != M_BUDDY) buddy::leave();
  mode = m;
  int rot = rotationFor(m);
  tft.setRotation(rot);
  gW = (rot & 1) ? 160 : 128; gH = (rot & 1) ? 128 : 160;
  fb.deleteSprite(); fb.setColorDepth(16);
  if (!fb.createSprite(gW, gH)) { Serial.println("Out of memory for the frame buffer"); while (true) delay(1000); }
  fb.setSwapBytes(true);
  tft.fillScreen(TFT_BLACK);
  switch (m) {
    case M_HOME:  home::enter(now);  break;
    case M_MUSIC: music::enter(now); break;
    case M_FOCUS: focus::enter(now); break;
    case M_BUDDY: buddy::enter(now); break;
  }
  toast(MODE_NAME[m], now); startSeq(S_SWITCH);
  Serial.printf("mode: %s (rotation %d)\n", MODE_NAME[m], rot);
}

// ---------------------------------------------------------------- MPU6050 (raw I2C, +-2 g)
static bool readAccel(float& ax, float& ay, float& az) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 6) != 6) return false;
  int16_t x=(Wire.read()<<8)|Wire.read(), y=(Wire.read()<<8)|Wire.read(), z=(Wire.read()<<8)|Wire.read();
  ax=x/16384.0f; ay=y/16384.0f; az=z/16384.0f;
  return true;
}
static ImuVec normalized(float x,float y,float z) {
  float n=sqrtf(x*x+y*y+z*z); if(n<0.001f) return {0,0,0}; return {x/n,y/n,z/n};
}
static float vecDot(const ImuVec& a,const ImuVec& b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
static const char* orientName(Orient o) { return o==O_UP?"up":o==O_RIGHT?"right":o==O_DOWN?"down":o==O_LEFT?"left":"none"; }
static void loadImuCalibration() {
  if(!imuPrefs.begin("spookify",false)) { Serial.println("IMU NVS unavailable; default mapping active"); return; }
  ImuCalibration saved; size_t n=imuPrefs.getBytes("imuCal",&saved,sizeof(saved)); imuPrefs.end();
  if(n==sizeof(saved) && saved.magic==IMU_CAL_MAGIC && (saved.mask&0xF0)==0) {
    imuCal=saved;
    Serial.printf("MPU calibration loaded: %u/4 poses\n",(unsigned)__builtin_popcount((unsigned)imuCal.mask));
  } else Serial.println("No MPU calibration found; default mapping active. Run C0..C3.");
}
static bool saveImuCalibration() {
  if(!imuPrefs.begin("spookify",false)) return false;
  size_t n=imuPrefs.putBytes("imuCal",&imuCal,sizeof(imuCal)); imuPrefs.end(); return n==sizeof(imuCal);
}
static bool captureImuPose(uint8_t index) {
  const char* names[4]={"upright","right-side-down","upside-down","left-side-down"};
  if(index>3) return false;
  Serial.printf("Hold %s still; sampling...\n",names[index]);
  float sx=0,sy=0,sz=0,sm=0; const int samples=60;
  for(int i=0;i<samples;i++) {
    float x,y,z; if(!readAccel(x,y,z)) { Serial.println("MPU read failed; pose not saved"); return false; }
    sx+=x; sy+=y; sz+=z; sm+=sqrtf(x*x+y*y+z*z); delay(15);
  }
  float ax=sx/samples,ay=sy/samples,az=sz/samples,mag=sm/samples;
  if(mag<0.75f || mag>1.25f) { Serial.printf("Rejected: acceleration magnitude %.2fg; hold still.\n",mag); return false; }
  imuCal.pose[index]=normalized(ax,ay,az); imuCal.mask|=(uint8_t)(1U<<index);
  if(!saveImuCalibration()) { Serial.println("NVS save failed"); return false; }
  Serial.printf("Saved %s: gravity=(%.3f, %.3f, %.3f), %u/4\n",names[index],imuCal.pose[index].x,imuCal.pose[index].y,imuCal.pose[index].z,(unsigned)__builtin_popcount((unsigned)imuCal.mask));
  if(imuCal.mask==0x0F) Serial.println("Calibration complete; measured pose mapping active.");
  else Serial.println("Capture remaining C0..C3 poses; default mapping remains active until all four are saved.");
  return true;
}
static void resetImuCalibration() {
  imuCal.mask=0; for(uint8_t i=0;i<4;i++) imuCal.pose[i]=IMU_DEFAULT_POSES[i];
  Serial.println(saveImuCalibration()?"Calibration cleared; default mapping restored.":"Reset in RAM only; NVS save failed.");
}
static Orient classifyPose(const ImuVec& v) {
  if(imuCal.mask==0x0F) {
    float best=-2; int idx=-1;
    for(int i=0;i<4;i++) { float score=vecDot(v,imuCal.pose[i]); if(score>best){best=score;idx=i;} }
    if(best<0.78f || idx<0) return O_NONE;
    return idx==0?O_UP:idx==1?O_RIGHT:idx==2?O_DOWN:O_LEFT;
  }
  if(v.y>0.65f && fabsf(v.x)<0.55f) return O_UP;
  if(v.y< -0.65f && fabsf(v.x)<0.55f) return O_DOWN;
  if(v.x< -0.65f && fabsf(v.y)<0.55f) return O_RIGHT;
  if(v.x>0.65f && fabsf(v.y)<0.55f) return O_LEFT;
  return O_NONE;
}
static void imuPoll(uint32_t now) {
  static uint32_t next=0,downSince=0,candSince=0,lastShake=0,nextDbg=0;
  static Orient cand=O_NONE; static float sx=0,sy=0,sz=0;
  if((int32_t)(now-next)<0) return;
  next=now+20;
  float ax,ay,az; if(!readAccel(ax,ay,az)){if(gImuOk)Serial.println("MPU6050 not answering");gImuOk=false;return;}
  gImuOk=true; float mag=sqrtf(ax*ax+ay*ay+az*az);
  if(fabsf(mag-1.0f)>0.9f && now-lastShake>1000){lastShake=now;gShake=true;}
  sx+=0.25f*(ax-sx); sy+=0.25f*(ay-sy); sz+=0.25f*(az-sz);
  ImuVec v=normalized(sx,sy,sz); gAx=v.x;gAy=v.y;gAz=v.z;
  if(az< -0.8f){if(!downSince)downSince=now;gFaceDown=now-downSince>800;}else{downSince=0;gFaceDown=false;}
  bool still=fabsf(mag-1.0f)<0.25f; Orient o=still?classifyPose(v):O_NONE;
  if(o!=cand){cand=o;candSince=now;}
  if(o!=O_NONE && o!=stableOrient && now-candSince>=700){
    stableOrient=o; Mode m=modeFor(o); Serial.printf("pose: %s\n",orientName(o)); if(m!=mode)startMode(m,now);
  }
  if(imuDebug && now>=nextDbg){nextDbg=now+500;Serial.printf("imu x=%.3f y=%.3f z=%.3f mag=%.2f pose=%s cal=%u/4\n",v.x,v.y,v.z,mag,orientName(o),(unsigned)__builtin_popcount((unsigned)imuCal.mask));}
}

// ---------------------------------------------------------------- DHT11 + APDS-9960
static void dhtPoll(uint32_t now) {
  static uint32_t next = 0;
  if ((int32_t)(now - next) < 0) return;
  next = now + 3000;
  float t = dht.readTemperature(); if (!isnan(t)) gTempC = t;
  float h = dht.readHumidity();    if (!isnan(h)) gHumi = h;
}
static void apdsPoll(uint32_t now) {            // swipes are only used in Music mode
  static uint32_t next = 0;
  if (!apdsOk || mode != M_MUSIC || (int32_t)(now - next) < 0) return;
  next = now + 60;
  uint8_t g = apds.readGesture();
  if (g) { Serial.printf("gesture: %d (1 up, 2 down, 3 left, 4 right)\n", g); music::gesture(g); }
}

// ---------------------------------------------------------------- serial commands
static void help() {
  Serial.println("commands (line ending Newline):");
  Serial.println("  T0830 set time   F30 focus minutes   M0..M3 force mode (0 clock 1 music 2 focus 3 buddy)");
  Serial.println("  n / p / space  next / back / play-pause (music)     m  mute buzzer");
  Serial.println("  o  stream MPU readings     C0 upright, C1 right-down, C2 upside-down, C3 left-down");
  Serial.println("  c  clear MPU calibration   r  swap landscape display rotations");
  Serial.println("  Calibrate all four positions in order; hold each still until the save message appears.");
}
static void runLine(const char* l, uint32_t now) {
  int v = atoi(l + 1);
  if (l[0] == 'T' && strlen(l) >= 5) home::setTime((l[1] - '0') * 10 + (l[2] - '0'), (l[3] - '0') * 10 + (l[4] - '0'));
  else if (l[0] == 'F') focus::setMinutes(v, now);
  else if (l[0] == 'M' && v >= 0 && v <= 3) startMode((Mode)v, now);
  else if (l[0] == 'C' && v >= 0 && v <= 3) captureImuPose((uint8_t)v);
}
static void runChar(char c, uint32_t now) {
  switch (c) {
    case 'n': case 'p': case ' ': if (mode == M_MUSIC) music::command(c); else Serial.println("(music commands only work in music mode)"); break;
    case 'm': gMuted = !gMuted; if (gMuted) buzzTone(0); Serial.println(gMuted ? "muted" : "buzzer on"); break;
    case 'o': imuDebug=!imuDebug; Serial.printf("IMU debug %s\n",imuDebug?"on":"off"); break;
    case 'c': resetImuCalibration(); break;
    case 'r': { int t = rotRight; rotRight = rotLeft; rotLeft = t; Serial.printf("landscape rotations: right=%d left=%d\n", rotRight, rotLeft); if (mode == M_MUSIC || mode == M_FOCUS) startMode(mode, now); break; }
    case 'h': help(); break;
    default: break;
  }
}
static void serialPoll(uint32_t now) {
  static char line[10]; static uint8_t n = 0; static bool inLine = false;
  while (Serial.available()) {
    char c = Serial.read();
    if (inLine) {
      if (c == '\n' || c == '\r') { runLine(line, now); inLine = false; n = 0; }
      else if (n < sizeof line - 1) { line[n++] = c; line[n] = 0; }
      continue;
    }
    if (c == 'T' || c == 'F' || c == 'M' || c == 'C') { inLine = true; n = 0; line[n++] = c; line[n] = 0; continue; }
    if (c != '\n' && c != '\r') runChar(c, now);
  }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT);
  Wire.begin();
  loadImuCalibration();
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x6B); Wire.write(0);                    // wake the MPU6050
  if (Wire.endTransmission() != 0) Serial.println("MPU6050 not found - pose switching off (use M0..M3 to change mode)");
  if (apds.begin()) { apds.enableProximity(true); apds.enableGesture(true); apdsOk = true; }
  else Serial.println("APDS-9960 not found - swipe gestures off (touch still works)");
  dht.begin();
#if USE_BUZZER
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, 2000, 8);
#else
  ledcSetup(0, 2000, 8); ledcAttachPin(PIN_BUZZER, 0);
#endif
#endif
  tft.init(); tft.fillScreen(TFT_BLACK);
  randomSeed(micros());
  home::init(); music::init();
  startMode(M_HOME, millis());
  help();
}

void loop() {
  static uint32_t lastFrame = 0; uint32_t now = millis();
  buzzerUpdate(now);
  if (now - lastFrame < 40) return;                       // 25 fps
  float dt = (now - lastFrame) / 1000.0f; if (dt > 0.2f) dt = 0.2f; lastFrame = now;

  gTouch = digitalRead(PIN_TOUCH) == HIGH;
  serialPoll(now);
  imuPoll(now);
  dhtPoll(now);
  apdsPoll(now);
  focus::tick(now);                                        // the timer keeps running (and rings) in every mode
  if (mode != M_BUDDY) gShake = false;

  switch (mode) {
    case M_HOME:  home::frame(now, dt);  break;
    case M_MUSIC: music::frame(now, dt); break;
    case M_FOCUS: focus::frame(now, dt); break;
    case M_BUDDY: buddy::frame(now, dt); break;
  }
  drawToast(now);
  fb.pushSprite(0, 0);
}
