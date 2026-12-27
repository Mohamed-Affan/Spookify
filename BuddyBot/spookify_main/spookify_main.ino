// =============================================================================
//  Spookify main  (ESP32 Dev Module + 1.8" ST7735 + MPU6050 + DHT11 + APDS-9960 + TTP223 + buzzer)
//
//  Turn the bot and it changes mode (the MPU6050 measures which side is down):
//
//      C0 upright .............. MUSIC   fake song: dancing Mimikyu with headphones, equalizer, lyrics (landscape)
//      C1 right-side-down ...... BUDDY   big Mimikyu that talks: tap, pet, shake, heat, sleep (portrait design)
//      C2 upside-down .......... FOCUS   orange digital clock: 25:00 countdown or stopwatch (landscape design)
//      C3 left-side-down ....... CLOCK   time, room temperature + humidity, Mimikyu walking on the scenery (portrait)
//
//  The mapping is the table POSE_MODE below. CALIBRATE once: send C0, C1, C2, C3 on the serial monitor, putting the bot
//  in each pose (and holding it still) when asked. The vectors are stored in flash. Without calibration the nominal
//  axes are used (X right, Y up). A pose must be held, still, for 0.3 s before the mode switches, so bumps, carrying
//  and shakes never switch it. Laying the bot flat does nothing. Each mode keeps its own screen rotation / size.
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
#include <Preferences.h>
#include <math.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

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
// Orient: O_UP..O_LEFT are numbered 1..4 so that (orient - 1) is the calibration slot: C0 upright, C1 right-side-down,
// C2 upside-down, C3 left-side-down.
enum Orient : uint8_t { O_NONE, O_UP, O_RIGHT, O_DOWN, O_LEFT };
enum CalState : uint8_t { CAL_IDLE, CAL_WAIT, CAL_SAMPLE };
struct V3 { float x, y, z; };
// calibration blob written by the earlier firmware on the `chatgpt` branch (NVS namespace "spookify", key "imuCal"); kept readable so a
// bot that was already calibrated with it does not have to be calibrated again. Layout must match that firmware exactly.
struct LegacyVec { float x, y, z; };
struct LegacyCal { uint32_t magic; uint8_t mask; LegacyVec pose[4]; };
static const uint32_t LEGACY_CAL_MAGIC = 0x53504F4F;
static const char* const MODE_NAME[] = {"clock", "music", "focus", "buddy"};
static Mode   mode = M_HOME;
static Orient stableOrient = O_NONE;
static int    rotRight = ROT_TILT_RIGHT, rotLeft = ROT_TILT_LEFT;
static bool   statsOn = false;
static bool   imuSwap = IMU_SWAP_XY, imuInvX = IMU_INV_X, imuInvY = IMU_INV_Y, imuDebug = false, apdsOk = false;

static int rotationFor(Mode m) { return m == M_HOME ? ROT_PORTRAIT : m == M_BUDDY ? ROT_UPSIDE : m == M_MUSIC ? rotRight : rotLeft; }
// Pose -> mode (user's edit 2026-12-27 23:10: Clock and Music swapped): C0 upright = Music, C1 right-side-down = Buddy
// (the talking Mimikyu), C2 upside-down = Focus, C3 left-side-down = Clock. NOTE: Buddy is a portrait design and Focus/Music are landscape designs,
// so Buddy is drawn sideways when the bot is turned right and Focus is drawn sideways when it is upside-down.
// To change it, edit this table only.
static const Mode POSE_MODE[4] = { M_MUSIC, M_BUDDY, M_FOCUS, M_HOME };
static Mode modeFor(Orient o) { return (o >= O_UP && o <= O_LEFT) ? POSE_MODE[o - 1] : M_HOME; }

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

// ---------------------------------------------------------------- MPU6050
constexpr uint8_t R_SMPLRT_DIV = 0x19, R_CONFIG = 0x1A, R_GYRO_CONFIG = 0x1B, R_ACCEL_CONFIG = 0x1C,
                  R_ACCEL_OUT = 0x3B, R_PWR_MGMT_1 = 0x6B, R_PWR_MGMT_2 = 0x6C, R_WHO_AM_I = 0x75;
constexpr float ACC_LSB_PER_G = 8192.0f;                 // +-4 g range (ACCEL_CONFIG = 0x08): strong shakes don't clip

static uint8_t  mpuWho = 0;
static uint32_t imuErrors = 0;                           // failed I2C reads since boot (shown by the o command)
static const char* const POSE_NAME[4] = {"upright", "right-side-down", "upside-down", "left-side-down"};

static bool mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
static bool mpuRead(uint8_t reg, uint8_t* buf, uint8_t n) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, (int)n) != (int)n) { while (Wire.available()) Wire.read(); return false; }
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}
// Full setup instead of just "wake up": identity check, reset, clock source, low-pass filter, sample rate, range.
// Every write is checked and the range register is read back. Returns false if the sensor is missing or misbehaving.
static bool mpuInit() {
  uint8_t who = 0;
  if (!mpuRead(R_WHO_AM_I, &who, 1)) return false;       // nothing answers at 0x68
  mpuWho = who;
  if (who == 0x00 || who == 0xFF) return false;          // bus stuck / floating
  bool ok = mpuWrite(R_PWR_MGMT_1, 0x80); delay(100);    // device reset (the chip powers up asleep)
  ok = mpuWrite(R_PWR_MGMT_1, 0x01) && ok; delay(10);    // wake, clock = gyro X PLL (steadier than the internal RC)
  ok = mpuWrite(R_PWR_MGMT_2, 0x00) && ok;               // all axes on
  ok = mpuWrite(R_CONFIG, 0x03) && ok;                   // digital low-pass: 44 Hz accel bandwidth
  ok = mpuWrite(R_SMPLRT_DIV, 9) && ok;                  // 1 kHz / (1 + 9) = 100 Hz output rate
  ok = mpuWrite(R_GYRO_CONFIG, 0x00) && ok;
  ok = mpuWrite(R_ACCEL_CONFIG, 0x08) && ok;             // +-4 g
  delay(50);
  uint8_t cfg = 0xFF;
  ok = mpuRead(R_ACCEL_CONFIG, &cfg, 1) && cfg == 0x08 && ok;
  return ok;
}
// One accelerometer sample in g. Rejects the all-zero / all-ones frames a glitching bus or a sleeping chip returns.
static bool readAccel(float& ax, float& ay, float& az) {
  uint8_t b[6];
  if (!mpuRead(R_ACCEL_OUT, b, 6)) return false;
  int16_t x = (int16_t)((b[0] << 8) | b[1]), y = (int16_t)((b[2] << 8) | b[3]), z = (int16_t)((b[4] << 8) | b[5]);
  if ((x == 0 && y == 0 && z == 0) || (x == -1 && y == -1 && z == -1)) return false;
  ax = x / ACC_LSB_PER_G; ay = y / ACC_LSB_PER_G; az = z / ACC_LSB_PER_G;
  return true;
}

// ---- small vector helpers
static inline float dot3(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float len3(const V3& a) { return sqrtf(dot3(a, a)); }
static inline V3 unit3(const V3& a) { float l = len3(a); return l > 1e-6f ? V3{a.x / l, a.y / l, a.z / l} : V3{0, 0, 0}; }
static void flagged(const V3& in, V3& out) {             // manual axis fixes (serial x / y / s), applied to every sample
  out = in;
  if (imuSwap) { float t = out.x; out.x = out.y; out.y = t; }
  if (imuInvX) out.x = -out.x;
  if (imuInvY) out.y = -out.y;
}

// ---- calibration data: one unit gravity vector per pose, kept in flash (NVS)
static V3   poseRef[4];                                  // the vectors in use (calibrated, or the nominal axes)
static bool poseSaved[4] = {false, false, false, false}; // true = comes from a calibration
static Preferences prefs;
static CalState calState = CAL_IDLE;
static int      calSlot = 0, calN = 0;
static uint32_t calT0 = 0;
static V3       calSum = {0, 0, 0}; static float calSq = 0;

static V3 nominalRef(int slot) {                         // used for a pose that has not been calibrated yet
  switch (slot) { case 0: return V3{0, 1, 0}; case 1: return V3{-1, 0, 0}; case 2: return V3{0, -1, 0}; default: return V3{1, 0, 0}; }
}
static bool refValid(const V3& v) { float l = len3(v); return isfinite(v.x) && isfinite(v.y) && isfinite(v.z) && l > 0.8f && l < 1.2f; }
static inline void nvsKey(char* k, char c, int i) { k[0] = c; k[1] = (char)('0' + i); k[2] = 0; }   // "x0" .. "z3"
static void calResetRefs() { for (int i = 0; i < 4; i++) { poseRef[i] = nominalRef(i); poseSaved[i] = false; } }
static void calSaveSlot(int i);                          // defined below
static bool calImportLegacy() {                         // old `chatgpt`-branch blob -> poseRef[] (read only; the old data is left in flash)
  LegacyCal L; size_t n = 0;
  if (prefs.begin("spookify", true)) { n = prefs.getBytes("imuCal", &L, sizeof(L)); prefs.end(); }
  if (n != sizeof(L) || L.magic != LEGACY_CAL_MAGIC || (L.mask & 0xF0)) return false;
  bool any = false;
  for (int i = 0; i < 4; i++) {
    if (!(L.mask & (1u << i))) continue;
    V3 v = {L.pose[i].x, L.pose[i].y, L.pose[i].z};
    if (refValid(v)) { poseRef[i] = unit3(v); poseSaved[i] = true; any = true; }
  }
  return any;
}
static void calLoad() {
  calResetRefs();
  if (!prefs.begin(CAL_NS, false)) { Serial.println("NVS not available: calibration will not be remembered"); return; }
  if (prefs.getUChar("ver", 0) == 1)
    for (int i = 0; i < 4; i++) {
      char k[3]; nvsKey(k, 'v', i); if (!prefs.getBool(k, false)) continue;
      V3 v; nvsKey(k, 'x', i); v.x = prefs.getFloat(k, 0); nvsKey(k, 'y', i); v.y = prefs.getFloat(k, 0); nvsKey(k, 'z', i); v.z = prefs.getFloat(k, 0);
      if (refValid(v)) { poseRef[i] = unit3(v); poseSaved[i] = true; }
    }
  prefs.end();
  if (!poseSaved[0] && !poseSaved[1] && !poseSaved[2] && !poseSaved[3] && IMPORT_LEGACY_CAL && calImportLegacy()) {   // nothing of ours yet: adopt the old calibration
    for (int i = 0; i < 4; i++) if (poseSaved[i]) calSaveSlot(i);
    Serial.println("MPU calibration imported from the earlier firmware (namespace spookify/imuCal)");
  }
}
static void calSaveSlot(int i) {
  if (!prefs.begin(CAL_NS, false)) { Serial.println("NVS not available: calibration NOT saved to flash"); return; }
  char k[3]; prefs.putUChar("ver", 1);
  nvsKey(k, 'v', i); prefs.putBool(k, true);
  nvsKey(k, 'x', i); prefs.putFloat(k, poseRef[i].x);
  nvsKey(k, 'y', i); prefs.putFloat(k, poseRef[i].y);
  nvsKey(k, 'z', i); prefs.putFloat(k, poseRef[i].z);
  prefs.end();
}
static void calClearAll() {
  if (prefs.begin(CAL_NS, false)) { prefs.clear(); prefs.end(); }
  if (prefs.begin("spookify", false)) { prefs.remove("imuCal"); prefs.end(); }   // deliberate reset only: the old blob would come back at boot otherwise
  calResetRefs(); calState = CAL_IDLE;
}
static void calStatus() {
  Serial.println("pose calibration (C0..C3):");
  for (int i = 0; i < 4; i++)
    Serial.printf("  C%d %-16s -> %-5s  %s  gravity=(%.2f, %.2f, %.2f)\n", i, POSE_NAME[i], MODE_NAME[POSE_MODE[i]], poseSaved[i] ? "calibrated" : "NOT calibrated (nominal axes)", poseRef[i].x, poseRef[i].y, poseRef[i].z);
  if (!(poseSaved[0] && poseSaved[1] && poseSaved[2] && poseSaved[3]))
    Serial.println("  >>> CALIBRATE: send C0, C1, C2, C3 one by one (bot upright / right-side-down / upside-down / left-side-down, held still). Until then the poses are guessed.");
  if (poseSaved[0] && poseSaved[1] && poseSaved[2] && poseSaved[3]) {
    float d02 = dot3(poseRef[0], poseRef[2]), d13 = dot3(poseRef[1], poseRef[3]), d01 = dot3(poseRef[0], poseRef[1]);
    Serial.printf("  geometry: upright.upside-down=%.2f (ideal -1)  right.left=%.2f (ideal -1)  upright.right=%.2f (ideal 0)\n", d02, d13, d01);
    if (d02 > -0.7f || d13 > -0.7f || fabsf(d01) > 0.5f) Serial.println("  WARNING: the four poses are not 90 degrees apart in the screen plane. Redo the odd ones (hold the bot square, not tilted forward/back).");
  }
}
static void calStart(int slot, uint32_t now) {
  if (!gImuOk) { Serial.println("MPU6050 not working - cannot calibrate"); return; }
  calSlot = slot; calState = CAL_WAIT; calT0 = now + IMU_CAL_DELAY_MS;
  Serial.printf("C%d: put the bot %s (%s mode) and hold it STILL. Measuring in %d s...\n", slot, POSE_NAME[slot], MODE_NAME[POSE_MODE[slot]], IMU_CAL_DELAY_MS / 1000);
  toast("cal: get ready", now, IMU_CAL_DELAY_MS);
}
static void calFail(const char* why, uint32_t now) {
  Serial.printf("C%d calibration FAILED: %s\n", calSlot, why);
  calState = CAL_IDLE; toast("cal failed", now, 1800); startSeq(S_WARN);
}
static void calFinish(uint32_t now) {
  float n = (float)calN; V3 m = {calSum.x / n, calSum.y / n, calSum.z / n};
  float len = len3(m), var = calSq / n - dot3(m, m);
  if (len < 0.85f || len > 1.15f) { char w[90]; snprintf(w, sizeof w, "gravity reads %.2f g, expected about 1.0 g. Keep the bot still and try again.", len); calFail(w, now); return; }
  if (var > 0.004f) { char w[90]; snprintf(w, sizeof w, "the bot moved while measuring (noise %.4f, limit 0.004). Hold it still.", var); calFail(w, now); return; }
  V3 u = unit3(m);
  for (int j = 0; j < 4; j++) {
    if (j == calSlot || !poseSaved[j]) continue;
    float d = dot3(u, poseRef[j]);
    if (d > 0.8f) { char w[96]; snprintf(w, sizeof w, "this looks the same as C%d (%s). Is the bot really in the %s pose?", j, POSE_NAME[j], POSE_NAME[calSlot]); calFail(w, now); return; }
    if (j == (calSlot + 2) % 4 && d > -0.5f) Serial.printf("  note: C%d (%s) should be the opposite of this pose but they are only %.2f apart (ideal -1)\n", j, POSE_NAME[j], d);
  }
  poseRef[calSlot] = u; poseSaved[calSlot] = true; calSaveSlot(calSlot);
  Serial.printf("C%d saved: %s = gravity (%.3f, %.3f, %.3f), noise %.5f\n", calSlot, POSE_NAME[calSlot], u.x, u.y, u.z, var);
  int left = 0; for (int i = 0; i < 4; i++) if (!poseSaved[i]) left++;
  if (left) Serial.printf("  %d pose(s) still to calibrate (send C? to list)\n", left); else { Serial.println("  all four poses calibrated and saved to flash."); calStatus(); }
  calState = CAL_IDLE; toast("cal saved", now, 1500); startSeq(S_CHIRP);
}

static const char* orientName(Orient o) { return o == O_UP ? "up" : o == O_RIGHT ? "right" : o == O_DOWN ? "down" : o == O_LEFT ? "left" : "none"; }

// ---- sampling, filtering, pose logic. Called every loop; takes a sample at most every 20 ms.
static V3       imuF = {0, 1, 0};                        // low-passed gravity vector (after the x/y/s fixes)
static float    imuDev = 0, imuMotion = 0, imuMag = 1;   // deviation of the newest sample from the filter, mean of that, |a|
static bool     imuStill = false, imuFirst = true;
static int      imuCand = -1; static uint32_t imuCandSince = 0, imuLastSwitch = 0, imuLastSample = 0, imuLastInit = 0;
static uint8_t  imuFails = 0;
static float    imuDots[4] = {0, 0, 0, 0};

static void imuPoll(uint32_t now) {
  static uint32_t next = 0, lastShake = 0, downSince = 0, nextDbg = 0;
  if ((int32_t)(now - next) < 0) return;
  next = now + 20;

  float ax, ay, az;
  if (!readAccel(ax, ay, az)) {
    imuErrors++;
    if (imuFails < 255) imuFails++;
    if (imuFails == 25 && gImuOk) { Serial.println("MPU6050 not answering (will keep retrying)"); gImuOk = false; imuFirst = true; imuCand = -1; if (calState != CAL_IDLE) calFail("MPU6050 stopped answering", now); }
    if (imuFails >= 25 && now - imuLastInit > 2000) {     // try to bring it back (loose wire, brown-out)
      imuLastInit = now;
      if (mpuInit()) { gImuOk = true; imuFails = 0; Serial.println("MPU6050 is back"); }
    }
    return;
  }
  imuFails = 0; gImuOk = true;
  V3 raw = {ax, ay, az}, v; flagged(raw, v);
  imuMag = len3(raw);
  if (fabsf(imuMag - 1.0f) > 0.9f && now - lastShake > 1000) { lastShake = now; gShake = true; }    // shake (strong acceleration)

  // low-pass with a time constant (so it behaves the same whatever the loop rate); motion = how far samples stray from it
  float dt = imuFirst ? 1.0f : (now - imuLastSample) * 0.001f; if (dt > 0.5f) dt = 0.5f; imuLastSample = now;
  float a = 1.0f - expf(-dt * 1000.0f / IMU_TAU_MS);
  if (imuFirst) { imuF = v; imuFirst = false; imuDev = 0; imuMotion = 0; }
  else {
    V3 d = {v.x - imuF.x, v.y - imuF.y, v.z - imuF.z};
    imuDev = len3(d); imuMotion += a * (imuDev - imuMotion);
    imuF.x += a * d.x; imuF.y += a * d.y; imuF.z += a * d.z;
  }
  gAx = imuF.x; gAy = imuF.y; gAz = imuF.z;
  imuStill = imuMotion < 0.10f && fabsf(imuMag - 1.0f) < 0.25f;          // not being carried, swung or shaken

  // face-down: screen side of the sensor facing the table for > 0.8 s (as before)
  if (az < -0.8f) { if (!downSince) downSince = now; gFaceDown = now - downSince > 800; } else { downSince = 0; gFaceDown = false; }

  // ---- calibration capture (uses the raw samples, not the filter)
  if (calState == CAL_WAIT && (int32_t)(now - calT0) >= 0) {
    calState = CAL_SAMPLE; calN = 0; calSum = {0, 0, 0}; calSq = 0;
    Serial.printf("C%d: measuring, keep still...\n", calSlot); toast("hold still", now, 1600);
  }
  if (calState == CAL_SAMPLE) {
    calSum.x += v.x; calSum.y += v.y; calSum.z += v.z; calSq += dot3(v, v);
    if (++calN >= IMU_CAL_SAMPLES) calFinish(now);
  }

  // ---- pose = the calibrated vector gravity is closest to
  float f = len3(imuF); V3 fu = f > 0.3f ? V3{imuF.x / f, imuF.y / f, imuF.z / f} : V3{0, 0, 0};
  int best = 0; for (int i = 0; i < 4; i++) { imuDots[i] = dot3(fu, poseRef[i]); if (imuDots[i] > imuDots[best]) best = i; }
  float second = -2; for (int i = 0; i < 4; i++) if (i != best && imuDots[i] > second) second = imuDots[i];
  int cur = (int)stableOrient - 1, cand = -1;
  if (imuStill && calState == CAL_IDLE) {
    if (cur >= 0 && imuDots[cur] >= POSE_STAY_DOT) cand = cur;                                     // still in the current pose (hysteresis)
    else if (imuDots[best] >= POSE_ENTER_DOT && imuDots[best] - second >= POSE_MARGIN) cand = best; // a new, clearly different pose
  }
  if (cand != imuCand) { imuCand = cand; imuCandSince = now; }
  if (cand >= 0 && cand != cur && now - imuCandSince >= POSE_DWELL_MS && now - imuLastSwitch >= POSE_GAP_MS) {
    stableOrient = (Orient)(cand + 1); imuLastSwitch = now;
    Mode m = modeFor(stableOrient);
    Serial.printf("pose: %s (%s)\n", POSE_NAME[cand], orientName(stableOrient));
    if (m != mode) startMode(m, now);
  }

  if (imuDebug && now >= nextDbg) {
    nextDbg = now + 500;
    Serial.printf("imu a=(%.2f,%.2f,%.2f) |a|=%.2f  f=(%.2f,%.2f,%.2f) motion=%.3f still=%d\n", v.x, v.y, v.z, imuMag, imuF.x, imuF.y, imuF.z, imuMotion, imuStill);
    Serial.printf("    dots up=%.2f right=%.2f down=%.2f left=%.2f  best=%s(%.2f) margin=%.2f cand=%s hold=%ums stable=%s mode=%s\n", imuDots[0], imuDots[1], imuDots[2], imuDots[3],
                  POSE_NAME[best], imuDots[best], imuDots[best] - second, cand < 0 ? "none" : POSE_NAME[cand], (unsigned)(cand < 0 ? 0 : now - imuCandSince), stableOrient == O_NONE ? "none" : POSE_NAME[stableOrient - 1], MODE_NAME[mode]);
    Serial.printf("    cal=[%c %c %c %c] state=%d  i2c_errors=%u  who=0x%02X  fixes: swap=%d invX=%d invY=%d\n", poseSaved[0] ? 'Y' : '-', poseSaved[1] ? 'Y' : '-', poseSaved[2] ? 'Y' : '-', poseSaved[3] ? 'Y' : '-',
                  (int)calState, (unsigned)imuErrors, mpuWho, imuSwap, imuInvX, imuInvY);
  }
}

// ---------------------------------------------------------------- DHT11 + APDS-9960
static void dhtPoll(uint32_t now) {
  static uint32_t next = 0;
  if ((int32_t)(now - next) < 0) return;
  next = now + 3000;
  float t = dht.readTemperature(); if (!isnan(t)) gTempC = t;
  float h = dht.readHumidity();    if (!isnan(h)) gHumi = h;
}
// Swipe reader that NEVER blocks. Adafruit's readGesture() is a while(1) loop that only ends when the swipe is finished or
// 300 ms pass without signal, so with the bot lying on its side (sensor facing the desk / a wall / a hand) it can spin for
// seconds: Music looked "stuck loading", ignored touch and flipped play/pause by itself. This does the same maths in small
// steps: one status read per poll, one FIFO read only when data is there, and a hard cap on how long one swipe may last.
static bool apdsReadReg(uint8_t reg, uint8_t* b, uint8_t n) {
  Wire.beginTransmission(0x39); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(0x39, (int)n) != (int)n) { while (Wire.available()) Wire.read(); return false; }
  for (uint8_t i = 0; i < n; i++) b[i] = Wire.read();
  return true;
}
static uint32_t apdsMaxUs = 0;                   // slowest apdsPoll() since the last `d` line
static void apdsPoll(uint32_t now) {            // swipes are only used in Music mode
  static uint32_t next = 0, quietUntil = 0, winStart = 0, lastAct = 0;
  static int uC = 0, dC = 0, lC = 0, rC = 0;
  if (!apdsOk || mode != M_MUSIC || (int32_t)(now - next) < 0) return;
  next = now + 25;
  uint32_t t0 = micros();
  auto reset = [&]() { uC = dC = lC = rC = 0; winStart = 0; };
  {
    bool quiet = (int32_t)(now - quietUntil) < 0;       // cooling down: still empty the FIFO, or old samples fire right after
    uint8_t st = 0, lvl = 0, buf[124];
    if (apdsReadReg(0xAF, &st, 1) && (st & 1) && apdsReadReg(0xAE, &lvl, 1) && lvl) {   // GSTATUS.GVALID, GFLVL
      if (lvl > 31) lvl = 31;
      if (apdsReadReg(0xFC, buf, lvl * 4) && !quiet) {                                    // GFIFO_U/D/L/R, one set of 4 per sample
        uint8_t got = 0; bool act = false;
        for (uint8_t i = 0; i < lvl && !got; i++) {
          const uint8_t* s = buf + i * 4;
          int ud = (abs((int)s[0] - (int)s[1]) > 13) ? (int)s[0] - (int)s[1] : 0;
          int lr = (abs((int)s[2] - (int)s[3]) > 13) ? (int)s[2] - (int)s[3] : 0;
          if (ud) { act = true; if (ud < 0) { if (dC > 0) got = APDS9960_UP;   else uC++; } else { if (uC > 0) got = APDS9960_DOWN;  else dC++; } }
          if (lr) { act = true; if (lr < 0) { if (rC > 0) got = APDS9960_LEFT; else lC++; } else { if (lC > 0) got = APDS9960_RIGHT; else rC++; } }
        }
        if (act) { lastAct = now; if (!winStart) winStart = now; }
        if (got) { reset(); quietUntil = now + GESTURE_COOLDOWN_MS; Serial.printf("gesture: %d (1 up, 2 down, 3 left, 4 right)\n", got); music::gesture(got); }
      }
    }
    if (quiet) reset();
    if (winStart && now - lastAct > 300) reset();                                  // swipe never finished: forget it
    if (winStart && now - winStart > 600) { reset(); quietUntil = now + 800; }      // endless hovering / reflections: give up for a moment
  }
  uint32_t us = micros() - t0; if (us > apdsMaxUs) apdsMaxUs = us;
}

// ---------------------------------------------------------------- serial commands
static void help() {
  Serial.println("commands (line ending Newline):");
  Serial.println("  T0830 set time   F30 focus minutes   M0..M3 force mode (0 clock 1 music 2 focus 3 buddy)");
  Serial.println("  BLE: connect to Spookify and write YYYY-MM-DD HH:MM:SS to its time characteristic.");
  Serial.println("  n / p / space  next / back / play-pause (music)     m  mute buzzer");
  Serial.println("  C0 C1 C2 C3  CALIBRATE a pose: C0 upright (clock)  C1 right-side-down (music)  C2 upside-down (focus)  C3 left-side-down (buddy)");
  Serial.println("               send it, then put the bot in that pose within 4 s and hold still.   C? = show calibration   CX or c = clear it");
  Serial.println("  o  stream MPU readings (toggle)     r  swap the two landscape rotations");
  Serial.println("  d  stats every 2 s (toggle): fps, worst frame / push time, free heap, sprite size   i  re-initialise the TFT (black screen test)");
  Serial.println("  x y s  flip X / flip Y / swap XY (only for poses that are NOT calibrated; recalibrate after using them)");
}
static void runLine(const char* l, uint32_t now) {
  int v = atoi(l + 1);
  if (l[0] == 'T' && strlen(l) >= 5) home::setTime((l[1] - '0') * 10 + (l[2] - '0'), (l[3] - '0') * 10 + (l[4] - '0'));
  else if (l[0] == 'F') focus::setMinutes(v, now);
  else if (l[0] == 'M' && v >= 0 && v <= 3) startMode((Mode)v, now);
  else if (l[0] == 'C') {
    if (l[1] >= '0' && l[1] <= '3' && l[2] == 0) calStart(l[1] - '0', now);
    else if (l[1] == '?' ) calStatus();
    else if ((l[1] == 'X' || l[1] == 'x') && l[2] == 0) { calClearAll(); Serial.println("calibration cleared (nominal axes in use)"); }
    else Serial.println("use C0 C1 C2 C3 (calibrate a pose), C? (status) or CX / c (clear)");
  }
}
static void runChar(char c, uint32_t now) {
  switch (c) {
    case 'n': case 'p': case ' ': if (mode == M_MUSIC) music::command(c); else Serial.println("(music commands only work in music mode)"); break;
    case 'c': calClearAll(); Serial.println("calibration cleared (nominal axes in use)"); break;
    case 'm': gMuted = !gMuted; if (gMuted) buzzTone(0); Serial.println(gMuted ? "muted" : "buzzer on"); break;
    case 'o': imuDebug = !imuDebug; break;
    case 'x': imuInvX = !imuInvX; Serial.printf("invX=%d (affects uncalibrated poses; recalibrate calibrated ones)\n", imuInvX); break;
    case 'y': imuInvY = !imuInvY; Serial.printf("invY=%d\n", imuInvY); break;
    case 's': imuSwap = !imuSwap; Serial.printf("swapXY=%d\n", imuSwap); break;
    case 'r': { int t = rotRight; rotRight = rotLeft; rotLeft = t; Serial.printf("landscape rotations: right=%d left=%d\n", rotRight, rotLeft); if (mode == M_MUSIC || mode == M_FOCUS) startMode(mode, now); break; }
    case 'd': statsOn = !statsOn; Serial.println(statsOn ? "stats on" : "stats off"); break;
    case 'i': tft.init(); startMode(mode, now); Serial.println("TFT re-initialised"); break;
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
  gImuOk = mpuInit();
  if (gImuOk) Serial.printf("MPU6050 ready (WHO_AM_I 0x%02X%s), +-4 g, 100 Hz, 44 Hz low-pass\n", mpuWho, mpuWho == 0x68 ? "" : " - not the usual 0x68, probably a clone: fine if the readings look right");
  else Serial.println("MPU6050 not found or not configured - pose switching off (use M0..M3 to change mode); will keep retrying");
  calLoad();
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
  calStatus();
}

void loop() {
  static uint32_t lastFrame = 0; uint32_t now = millis();
  buzzerUpdate(now);
  imuPoll(now);                                           // own 20 ms gate, runs at full loop speed
  if (now - lastFrame < 40) return;                       // 25 fps
  float dt = (now - lastFrame) / 1000.0f; if (dt > 0.2f) dt = 0.2f; lastFrame = now;

  gTouch = digitalRead(PIN_TOUCH) == HIGH;
  static bool touchWasDown = false;
  if (gTouch && !touchWasDown) startSeq(S_CLICK); // beep once on touch press, not continuously while held
  touchWasDown = gTouch;
  serialPoll(now);
  dhtPoll(now);
  apdsPoll(now);
  focus::tick(now);                                        // the timer keeps running (and rings) in every mode
  if (mode != M_BUDDY) gShake = false;

  uint32_t t0 = micros();
  switch (mode) {
    case M_HOME:  home::frame(now, dt);  break;
    case M_MUSIC: music::frame(now, dt); break;
    case M_FOCUS: focus::frame(now, dt); break;
    case M_BUDDY: buddy::frame(now, dt); break;
  }
  drawToast(now);
  uint32_t t1 = micros();
  fb.pushSprite(0, 0);
  uint32_t t2 = micros();

  // `d` on the serial monitor: one line every 2 s, so a "frozen" or black screen can be told apart from a stuck loop
  static uint32_t statT = 0, statFrames = 0, drawMax = 0, pushMax = 0;
  statFrames++; if (t1 - t0 > drawMax) drawMax = t1 - t0; if (t2 - t1 > pushMax) pushMax = t2 - t1;
  if (now - statT >= 2000) {
    if (statsOn) Serial.printf("stats: mode=%s rot=%d fb=%dx%d fps=%.1f draw_max=%luus push_max=%luus heap=%u min_heap=%u apds=%d apds_max=%luus\n", MODE_NAME[mode], rotationFor(mode), fb.width(), fb.height(),
                               statFrames * 1000.0f / (now - statT + 1), (unsigned long)drawMax, (unsigned long)pushMax, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), (int)apdsOk, (unsigned long)apdsMaxUs); apdsMaxUs = 0;
    statT = now; statFrames = 0; drawMax = 0; pushMax = 0;
  }
}
