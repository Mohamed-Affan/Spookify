// =============================================================================
//  common.h - things every mode of spookify_main shares (included once, from spookify_main.ino)
//  pins, TFT + frame buffer, sensor values, buzzer sequencer, 5x7 text, mode-name toast
// =============================================================================
#pragma once

// ---- pins (source of truth: README / CLAUDE.md) ----
constexpr uint8_t PIN_TOUCH  = 33;   // TTP223 OUT
constexpr uint8_t PIN_BUZZER = 25;   // buzzer +
constexpr uint8_t PIN_DHT    = 26;   // DHT11 data
constexpr uint8_t MPU_ADDR   = 0x68; // MPU6050 on I2C (SDA 21, SCL 22), shared with the APDS-9960 (0x39)

// ---- tuning you may want to change on the real hardware ----
// Calibration store. The OLD store ("spkimu" and the chatgpt-branch blob) is ignored on purpose: the user's bot showed Buddy when
// turned to the Focus side, i.e. the saved poses did not match the slots. A fresh start means C0..C3 must be done again.
#ifndef IMPORT_LEGACY_CAL
#define IMPORT_LEGACY_CAL 0
#endif
#define CAL_NS "spkimu2"
#define USE_BUZZER 1                 // buzzer hardware on
#define TOUCH_BEEP_ONLY 1            // 1 = only the touch beep sounds; 0 = all sound effects and the music melody
// MPU6050 pose detection. The reliable way is the four-pose calibration (serial C0..C3, see README): the bot
// remembers the gravity vector of each pose, whatever way round the MPU6050 is soldered. Until a pose is
// calibrated, the NOMINAL axes below are used for it (X points to the right of the screen, Y to the top, when
// the bot stands upright). The x / y / s serial commands and these three flags are only for that fallback.
#define IMU_SWAP_XY 0
#define IMU_INV_X   0
#define IMU_INV_Y   0
#define POSE_ENTER_DOT 0.85f         // a pose is recognised when gravity is within ~32 deg of its calibrated vector
#define POSE_STAY_DOT  0.70f         // ...and kept until gravity is more than ~45 deg away (hysteresis)
#define POSE_MARGIN    0.20f         // the best pose must beat the second best by this much (dot product)
#define POSE_DWELL_MS  300           // a pose must be held this long (and be still) before the mode switches (was 700: felt slow when going back to the Clock)
#define POSE_GAP_MS    250           // minimum time between two mode switches (was 600)
#define IMU_TAU_MS     60.0f         // low-pass filter time constant for the pose vector (was 120)
#define IMU_CAL_DELAY_MS 4000        // time you get to put the bot in the pose after sending C0..C3
#define IMU_CAL_SAMPLES  50          // samples averaged during a calibration (about 1-2 s)
// TFT rotation per MODE. Clock = 0 and Buddy = 2 are portrait (128x160), Music and Focus are landscape (160x128,
// rotation 1 or 3). Each mode keeps its own framebuffer size, so every mode renders correctly whichever pose it is
// mapped to (the pose -> mode table is in spookify_main.ino). If a landscape screen shows upside-down, serial r swaps 1 <-> 3.
#define ROT_TILT_RIGHT 1             // Music (landscape). Flipped 180 deg on 2026-12-27 23:55 at the user's request (was 3); `r` on the serial monitor swaps 1 <-> 3
#define ROT_TILT_LEFT  3             // Focus (landscape). Flipped 180 deg on 2026-12-27 23:55 at the user's request (was 1); `r` swaps 1 <-> 3
#define ROT_PORTRAIT   2             // Clock (portrait). Hardware finding: 0 showed the clock upside-down on the real panel, 2 is right
#define ROT_UPSIDE     0             // Buddy (portrait), shown when the bot is upside-down: the clock's rotation turned 180 deg, so it reads upright from the user's side
#define GESTURE_COOLDOWN_MS 500      // ignore a repeated swipe for this long (one hand wave can report several)
// APDS-9960 swipe mapping, seen from the sensor's own axes. In Music mode the bot lies on its side, so the
// sensor's UP/DOWN are the swipes you make left/right in front of the screen. Swap them if next/back feel reversed.
#define GESTURE_NEXT   APDS9960_UP
#define GESTURE_BACK   APDS9960_DOWN
#define GESTURE_PLAY_A APDS9960_LEFT
#define GESTURE_PLAY_B APDS9960_RIGHT

// ---- display ----
TFT_eSPI tft;
TFT_eSprite fb(&tft);                // off-screen frame buffer (128x160 or 160x128), pushed once per frame
DHT dht(PIN_DHT, DHT11);
Adafruit_APDS9960 apds;
static int gW = 128, gH = 160;       // size of the current frame buffer

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint8_t lerp8(uint8_t a, uint8_t b, float f) { return (uint8_t)(a + (b - a) * f + 0.5f); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---- shared inputs / sensors (written by the main loop, read by the modes) ----
static bool  gTouch = false;         // TTP223 currently pressed
static float gTempC = NAN, gHumi = NAN;   // DHT11 (NAN until the first good reading)
static bool  gImuOk = false;
static float gAx = 0, gAy = 1, gAz = 0;   // smoothed accel in g (sensor axes, after the x / y / s fixes), for debugging
static bool  gShake = false;         // set when a shake is detected; Buddy mode consumes it
static bool  gFaceDown = false;      // face-down for more than 0.8 s
static bool  gMuted = false;

// ---------------------------------------------------------------- buzzer (non-blocking)
struct Tone { uint16_t f, ms; };      // frequency Hz (0 = rest), duration ms; {0,0} ends a sequence
static const Tone S_CLICK[]   = {{1200, 55}, {0, 0}}; // short confirmation beep on every new touch press
static const Tone S_CHIRP[]   = {{660, 70}, {990, 90}, {0, 0}};
static const Tone S_HAPPY[]   = {{784, 60}, {988, 60}, {1175, 90}, {0, 0}};
static const Tone S_PURR[]    = {{110, 60}, {130, 60}, {110, 60}, {130, 60}, {0, 0}};
static const Tone S_RATTLE[]  = {{900, 40}, {0, 20}, {800, 40}, {0, 20}, {650, 40}, {0, 20}, {500, 60}, {0, 0}};
static const Tone S_WARN[]    = {{1200, 150}, {0, 0}};
static const Tone S_ALARM[]   = {{880, 120}, {0, 40}, {1175, 120}, {0, 40}, {1568, 160}, {0, 0}};
static const Tone S_LULLABY[] = {{523, 250}, {392, 400}, {0, 0}};
static const Tone S_SWITCH[]  = {{523, 40}, {784, 60}, {0, 0}};
static const Tone* seq = nullptr; static uint8_t seqIdx = 0; static uint32_t seqNext = 0;

static void buzzTone(int f) {
#if USE_BUZZER
  if (gMuted && f) return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_BUZZER, f);
#else
  ledcWriteTone(0, f);
#endif
#else
  (void)f;
#endif
}
static void startSeq(const Tone* s) {
  if (TOUCH_BEEP_ONLY && s != S_CLICK) return;
  seq = s; seqIdx = 0; seqNext = 0;
}
static void buzzerUpdate(uint32_t now) {
  if (!seq || (int32_t)(now - seqNext) < 0) return;
  if (seq[seqIdx].ms == 0) { buzzTone(0); seq = nullptr; return; }
  buzzTone(seq[seqIdx].f);
  seqNext = now + seq[seqIdx].ms;
  ++seqIdx;
}

// ---------------------------------------------------------------- 5x7 lowercase pixel font
// each glyph = 7 rows, bit 4 = leftmost pixel. a-z, 0-9, ':' '.' '-' '!' '?' ',' ''' '%'
static const uint8_t FONT[44][7] = {
  {0,0,0b01110,0b00001,0b01111,0b10001,0b01111},            // a
  {0b10000,0b10000,0b10110,0b11001,0b10001,0b10001,0b11110},// b
  {0,0,0b01110,0b10000,0b10000,0b10001,0b01110},            // c
  {0b00001,0b00001,0b01101,0b10011,0b10001,0b10001,0b01111},// d
  {0,0,0b01110,0b10001,0b11111,0b10000,0b01110},            // e
  {0b00110,0b01001,0b01000,0b11100,0b01000,0b01000,0b01000},// f
  {0,0,0b01111,0b10001,0b01111,0b00001,0b01110},            // g
  {0b10000,0b10000,0b10110,0b11001,0b10001,0b10001,0b10001},// h
  {0b00100,0,0b01100,0b00100,0b00100,0b00100,0b01110},      // i
  {0b00010,0,0b00110,0b00010,0b00010,0b10010,0b01100},      // j
  {0b10000,0b10000,0b10010,0b10100,0b11000,0b10100,0b10010},// k
  {0b01100,0b00100,0b00100,0b00100,0b00100,0b00100,0b01110},// l
  {0,0,0b11010,0b10101,0b10101,0b10101,0b10101},            // m
  {0,0,0b10110,0b11001,0b10001,0b10001,0b10001},            // n
  {0,0,0b01110,0b10001,0b10001,0b10001,0b01110},            // o
  {0,0,0b11110,0b10001,0b11110,0b10000,0b10000},            // p
  {0,0,0b01111,0b10001,0b01111,0b00001,0b00001},            // q
  {0,0,0b10110,0b11001,0b10000,0b10000,0b10000},            // r
  {0,0,0b01111,0b10000,0b01110,0b00001,0b11110},            // s
  {0b01000,0b01000,0b11100,0b01000,0b01000,0b01001,0b00110},// t
  {0,0,0b10001,0b10001,0b10001,0b10011,0b01101},            // u
  {0,0,0b10001,0b10001,0b10001,0b01010,0b00100},            // v
  {0,0,0b10001,0b10001,0b10101,0b10101,0b01010},            // w
  {0,0,0b10001,0b01010,0b00100,0b01010,0b10001},            // x
  {0,0,0b10001,0b10001,0b01111,0b00001,0b01110},            // y
  {0,0,0b11111,0b00010,0b00100,0b01000,0b11111},            // z
  {0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110},// 0
  {0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110},// 1
  {0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111},// 2
  {0b01110,0b10001,0b00001,0b00110,0b00001,0b10001,0b01110},// 3
  {0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010},// 4
  {0b11111,0b10000,0b11110,0b00001,0b00001,0b10001,0b01110},// 5
  {0b00110,0b01000,0b10000,0b11110,0b10001,0b10001,0b01110},// 6
  {0b11111,0b00001,0b00010,0b00100,0b01000,0b01000,0b01000},// 7
  {0b01110,0b10001,0b10001,0b01110,0b10001,0b10001,0b01110},// 8
  {0b01110,0b10001,0b10001,0b01111,0b00001,0b00010,0b01100},// 9
  {0,0b00100,0,0,0b00100,0,0},                              // :
  {0,0,0,0,0,0b01100,0b01100},                              // .
  {0,0,0,0b01110,0,0,0},                                    // -
  {0b00100,0b00100,0b00100,0b00100,0b00100,0,0b00100},      // !
  {0b01110,0b10001,0b00001,0b00110,0b00100,0,0b00100},      // ?
  {0,0,0,0,0,0b00100,0b01000},                              // ,
  {0b00100,0b00100,0b01000,0,0,0,0},                        // '
  {0b11001,0b11010,0b00010,0b00100,0b01000,0b01011,0b10011},// %
};
static const uint8_t* glyph(char c) {
  if (c >= 'a' && c <= 'z') return FONT[c - 'a'];
  if (c >= '0' && c <= '9') return FONT[26 + c - '0'];
  switch (c) { case ':': return FONT[36]; case '.': return FONT[37]; case '-': return FONT[38]; case '!': return FONT[39];
               case '?': return FONT[40]; case ',': return FONT[41]; case '\'': return FONT[42]; case '%': return FONT[43]; }
  return nullptr;                                           // space / unknown
}
static const uint16_t C_OUTL = rgb(6, 4, 26);
static int textPx(const char* s) { int n = strlen(s); return n ? n * 6 - 1 : 0; }
// text with a 1 px outline (outline = false: plain). colors[] = per-character colours (optional)
static void drawText(const char* s, int x, int y, uint16_t col, const uint16_t* colors = nullptr, bool outline = true, uint16_t outl = C_OUTL) {
  for (int pass = outline ? 0 : 1; pass < 2; pass++) {
    for (int n = 0; s[n]; n++) {
      const uint8_t* g = glyph(s[n]); if (!g) continue;
      uint16_t c = colors ? colors[n] : col;
      for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) {
        if (!(g[r] & (1 << (4 - k)))) continue;
        int px = x + n * 6 + k, py = y + r;
        if (pass == 0) { for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) if (dx || dy) fb.drawPixel(px + dx, py + dy, outl); }
        else fb.drawPixel(px, py, c);
      }
    }
  }
}

// ---------------------------------------------------------------- mode-name toast (drawn on top of every mode)
static const char* toastText = nullptr; static uint32_t toastUntil = 0;
static void toast(const char* t, uint32_t now, uint32_t ms = 1400) { toastText = t; toastUntil = now + ms; }
static void drawToast(uint32_t now) {
  if (!toastText || (int32_t)(now - toastUntil) >= 0) return;
  int w = textPx(toastText) + 10, x = (gW - w) / 2, y = gH - 17;
  fb.fillRect(x, y, w, 13, rgb(14, 27, 57)); fb.fillRect(x + 1, y + 1, w - 2, 11, rgb(255, 250, 224));
  drawText(toastText, x + 5, y + 3, rgb(14, 27, 57), nullptr, false);
}
