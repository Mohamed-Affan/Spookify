// =============================================================================
//  Spookify main  (ESP32 Dev Module + 1.8" ST7735 + MPU6050 + DHT11 + APDS-9960 + TTP223 + buzzer)
//
//  Turn the bot and it changes mode (the MPU6050 measures which side is down):
//
//      upright .............. CLOCK   time, room temperature + humidity, Mimikyu walking on the scenery (portrait)
//      turned right 90 deg .. MUSIC   fake song: dancing Mimikyu with headphones, equalizer, lyrics (landscape)
//      turned left 90 deg ... FOCUS   orange digital clock: 25:00 countdown or stopwatch (landscape)
//      upside-down .......... BUDDY   big Mimikyu that talks: tap, pet, shake, heat, sleep (portrait)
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
//  Not tested on hardware yet - see CLAUDE.md for the checklist (axis directions, rotations, gestures).
//
//  Libraries: TFT_eSPI (User_Setup.h as in the README), "DHT sensor library" (Adafruit), "Adafruit APDS9960 Library".
//  The older sketches (home_screen_v1, song_testv1, mimikyu_buddy) are untouched and still work on their own.
// =============================================================================
#include <Wire.h>
#include <TFT_eSPI.h>
#include <DHT.h>
#include <Adafruit_APDS9960.h>
#include <math.h>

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
static bool   imuSwap = IMU_SWAP_XY, imuInvX = IMU_INV_X, imuInvY = IMU_INV_Y, imuDebug = false, apdsOk = false;

static int rotationFor(Mode m) { return m == M_HOME ? 0 : m == M_BUDDY ? 2 : m == M_MUSIC ? rotRight : rotLeft; }
static Mode modeFor(Orient o) { return o == O_RIGHT ? M_MUSIC : o == O_LEFT ? M_FOCUS : o == O_DOWN ? M_BUDDY : M_HOME; }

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
  int16_t x = (Wire.read() << 8) | Wire.read();
  int16_t y = (Wire.read() << 8) | Wire.read();
  int16_t z = (Wire.read() << 8) | Wire.read();
  ax = x / 16384.0f; ay = y / 16384.0f; az = z / 16384.0f;
  return true;
}
static const char* orientName(Orient o) { return o == O_UP ? "up" : o == O_RIGHT ? "right" : o == O_DOWN ? "down" : o == O_LEFT ? "left" : "none"; }

static void imuPoll(uint32_t now) {
  static uint32_t next = 0, downSince = 0, candSince = 0, lastShake = 0, nextDbg = 0; static Orient cand = O_NONE;
  if ((int32_t)(now - next) < 0) return;
  next = now + 20;
  float ax, ay, az;
  if (!readAccel(ax, ay, az)) { if (gImuOk) Serial.println("MPU6050 not answering"); gImuOk = false; return; }
  gImuOk = true;
  float mag = sqrtf(ax * ax + ay * ay + az * az);
  if (fabsf(mag - 1.0f) > 0.9f && now - lastShake > 1000) { lastShake = now; gShake = true; }          // shake
  float x = ax, y = ay;
  if (imuSwap) { float t = x; x = y; y = t; }
  if (imuInvX) x = -x;
  if (imuInvY) y = -y;
  gAx += 0.25f * (x - gAx); gAy += 0.25f * (y - gAy); gAz += 0.25f * (az - gAz);
  if (az < -0.8f) { if (!downSince) downSince = now; gFaceDown = now - downSince > 800; } else { downSince = 0; gFaceDown = false; }   // face-down

  bool still = fabsf(mag - 1.0f) < 0.3f;                      // only judge the pose when the bot is not being swung around
  Orient o = O_NONE;
  if (still) {
    if (gAy > 0.65f && fabsf(gAx) < 0.55f) o = O_UP;
    else if (gAy < -0.65f && fabsf(gAx) < 0.55f) o = O_DOWN;
    else if (gAx < -0.65f && fabsf(gAy) < 0.55f) o = O_RIGHT;   // right side down = turned clockwise
    else if (gAx > 0.65f && fabsf(gAy) < 0.55f) o = O_LEFT;
    if (o != cand) { cand = o; candSince = now; }
    if (cand != O_NONE && cand != stableOrient && now - candSince >= 700) {
      stableOrient = cand;
      Mode m = modeFor(stableOrient);
      Serial.printf("pose: %s\n", orientName(stableOrient));
      if (m != mode) startMode(m, now);
    }
  }
  if (imuDebug && now >= nextDbg) { nextDbg = now + 500; Serial.printf("imu x=%.2f y=%.2f z=%.2f  pose=%s  (swap=%d invX=%d invY=%d)\n", gAx, gAy, gAz, orientName(o), imuSwap, imuInvX, imuInvY); }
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
  Serial.println("  o  stream MPU readings     x y s  flip X / flip Y / swap XY     r  swap the two landscape rotations");
}
static void runLine(const char* l, uint32_t now) {
  int v = atoi(l + 1);
  if (l[0] == 'T' && strlen(l) >= 5) home::setTime((l[1] - '0') * 10 + (l[2] - '0'), (l[3] - '0') * 10 + (l[4] - '0'));
  else if (l[0] == 'F') focus::setMinutes(v, now);
  else if (l[0] == 'M' && v >= 0 && v <= 3) startMode((Mode)v, now);
}
static void runChar(char c, uint32_t now) {
  switch (c) {
    case 'n': case 'p': case ' ': if (mode == M_MUSIC) music::command(c); else Serial.println("(music commands only work in music mode)"); break;
    case 'm': gMuted = !gMuted; if (gMuted) buzzTone(0); Serial.println(gMuted ? "muted" : "buzzer on"); break;
    case 'o': imuDebug = !imuDebug; break;
    case 'x': imuInvX = !imuInvX; Serial.printf("invX=%d\n", imuInvX); break;
    case 'y': imuInvY = !imuInvY; Serial.printf("invY=%d\n", imuInvY); break;
    case 's': imuSwap = !imuSwap; Serial.printf("swapXY=%d\n", imuSwap); break;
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
    if (c == 'T' || c == 'F' || c == 'M') { inLine = true; n = 0; line[n++] = c; line[n] = 0; continue; }
    if (c != '\n' && c != '\r') runChar(c, now);
  }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT);
  Wire.begin();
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
