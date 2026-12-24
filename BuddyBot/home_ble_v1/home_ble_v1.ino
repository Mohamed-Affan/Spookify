// =============================================================================
//  Spookify - Home screen + BLE time sync   (home_ble_v1)
//
//  Same as home_screen_v1, plus:
//    * BLE: the bot advertises as "Spookify". A phone writes the CURRENT LOCAL TIME to it
//      and the clock then shows the real time, and the date + day ("thu 24 dec") appears above the clock.
//    * A small Bluetooth icon at the top right: blinking dim = waiting for a phone, blue = connected.
//    * The clock keeps running on millis() after the sync (no RTC), so it forgets the time on power-off.
//      Sync again after each power-up. Until the first sync the clock starts at the compile time and
//      no date is shown.
//
//  BLE protocol
//    Service         5b8d0001-6e1a-4c3b-9f0e-7a1d2c3b4e5f
//    Time (write)    5b8d0002-6e1a-4c3b-9f0e-7a1d2c3b4e5f
//      text  "YYYY-MM-DD HH:MM:SS"   e.g. 2026-12-24 14:10:05   (phone LOCAL time, 24 h)
//      or 7 bytes: year (uint16 little endian), month, day, hour, minute, second
//    Easiest sender: tools/ble_time_sync.html (Web Bluetooth, Chrome on Android) or the nRF Connect app.
//
//  Serial (115200, Newline):  T0830 = set time 08:30,   S2026-12-24 14:10:05 = set date and time.
//  Touch: tap = hop + heart.  Hold 1 s = jump to the next time-of-day (demo).
//
//  Needs: TFT_eSPI (User_Setup.h as in the README), "DHT sensor library" (Adafruit), the ESP32 BLE
//  library (built in). If the upload says "Sketch too big", pick Tools > Partition Scheme > "Huge APP".
//  Pins: see README / CLAUDE.md. Assets: home_assets.h (same file as home_screen_v1).
// =============================================================================
#include <TFT_eSPI.h>
#include <DHT.h>
#include <math.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include "home_assets.h"

// ---- pins ----
constexpr uint8_t PIN_TOUCH = 33;   // TTP223 OUT
constexpr uint8_t PIN_DHT   = 26;   // DHT11 data

// ---- tuning ----
#define TIME_SCALE 1.0f             // 1 = real time. 60 = a whole day in 24 minutes (demo)
constexpr uint16_t FRAME_MS = 40;   // 25 fps
constexpr int W = 128, H = 160;

TFT_eSPI tft;
TFT_eSprite fb(&tft);               // off-screen frame buffer, pushed once per frame (no flicker)
DHT dht(PIN_DHT, DHT11);

// ---------------------------------------------------------------- small helpers
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint8_t lerp8(uint8_t a, uint8_t b, float f) { return (uint8_t)(a + (b - a) * f + 0.5f); }
static inline uint16_t tinted(const uint8_t* c, const uint8_t* t) { return rgb(c[0] * t[0] / 255, c[1] * t[1] / 255, c[2] * t[2] / 255); }
static inline uint16_t darken(uint16_t c) { return ((c & 0xF7DE) >> 1) + ((c & 0xE79C) >> 2); }   // ~75% brightness

const uint16_t NAVY = rgb(14, 27, 57), CREAM = rgb(255, 250, 224);

// ---------------------------------------------------------------- clock + calendar
// Local time kept as seconds since 1970-01-01 00:00 (the day number gives date and weekday).
// Before the first BLE sync the day number is 0 and the date is hidden.
static uint64_t clkBaseSec = 0; static uint32_t clkBaseMs = 0; static bool timeSynced = false;
static uint64_t nowSec() { return clkBaseSec + (uint64_t)((millis() - clkBaseMs) * (double)TIME_SCALE) / 1000ULL; }
static uint32_t secOfDay() { return (uint32_t)(nowSec() % 86400ULL); }
static void setClock(int h, int m, int s) {          // change the time of day, keep the date
  uint64_t day = nowSec() / 86400ULL; clkBaseSec = day * 86400ULL + h * 3600UL + m * 60UL + s; clkBaseMs = millis();
}
static void keepClockFresh() {                       // keep the millis() difference small (it wraps after 49 days)
  uint32_t es = (millis() - clkBaseMs) / 1000;
  if (TIME_SCALE == 1.0f && es >= 3600) { clkBaseSec += es; clkBaseMs += es * 1000UL; }
}
static int64_t daysFromCivil(int y, int m, int d) {  // days since 1970-01-01 (proleptic Gregorian)
  y -= m <= 2; int64_t era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int64_t)doe - 719468;
}
static void civilFromDays(int64_t z, int& y, int& m, int& d) {
  z += 719468; int64_t era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; y = (int)(yoe + era * 400);
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1); m = (int)(mp < 10 ? mp + 3 : mp - 9); y += (m <= 2);
}
static bool setDateTime(int Y, int Mo, int D, int h, int mi, int sec) {
  if (Y < 2020 || Y > 2099 || Mo < 1 || Mo > 12 || D < 1 || D > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 59) return false;
  int y2, m2, d2; int64_t days = daysFromCivil(Y, Mo, D); civilFromDays(days, y2, m2, d2);
  if (y2 != Y || m2 != Mo || d2 != D) return false;  // e.g. 31 Feb
  clkBaseSec = (uint64_t)days * 86400ULL + h * 3600UL + mi * 60UL + sec; clkBaseMs = millis(); timeSynced = true;
  return true;
}

// ---------------------------------------------------------------- time-of-day look
struct Key { float h; uint8_t top[3], mid[3], hor[3], tint[3]; uint8_t stars; };
static const Key KEYS[] = {
  {  0.0f, {  3,  5, 22}, { 10, 14, 44}, { 22, 28, 70}, { 96,106,158}, 255 },   // late night
  {  4.5f, {  3,  5, 22}, { 10, 14, 44}, { 22, 28, 70}, { 96,106,158}, 255 },
  {  6.0f, { 70, 90,160}, {190,140,170}, {255,170,130}, {190,178,200},  60 },   // dawn
  {  8.0f, {120,190,240}, {185,222,245}, {255,232,200}, {240,240,232},   0 },   // morning
  { 12.0f, {119,201,248}, {172,220,248}, {197,229,247}, {255,255,255},   0 },   // afternoon
  { 16.5f, {119,201,248}, {172,220,248}, {197,229,247}, {255,255,255},   0 },
  { 18.0f, { 80,110,190}, {240,150,120}, {255,200,120}, {255,210,178},   0 },   // evening
  { 19.5f, { 40, 40,100}, {150, 70,110}, {240,120, 90}, {178,140,158},  90 },   // dusk
  { 21.0f, {  8, 12, 40}, { 22, 30, 80}, { 50, 60,120}, {102,115,178}, 255 },   // night
  { 24.0f, {  3,  5, 22}, { 10, 14, 44}, { 22, 28, 70}, { 96,106,158}, 255 },
};
constexpr int NKEYS = sizeof(KEYS) / sizeof(KEYS[0]);

struct Look { uint8_t top[3], mid[3], hor[3], tint[3], stars; } look;
constexpr int KBANDS = 14;
static uint16_t bandCol[KBANDS];          // sky gradient steps (dithered between rows)
static uint16_t landCol[LAND_COLORS];     // land palette after tint
static uint16_t cloudCol[4];
static uint16_t mimCol[7];

static void skyAt(float t, uint8_t* o) {
  const uint8_t *a, *b; float f;
  if (t < 0.25f)      { a = look.top; b = look.top; f = 0; }
  else if (t < 0.65f) { a = look.top; b = look.mid; f = (t - 0.25f) / 0.40f; }
  else                { a = look.mid; b = look.hor; f = (t - 0.65f) / 0.35f; }
  for (int i = 0; i < 3; i++) o[i] = lerp8(a[i], b[i], f);
}

static void updateLook(float hour) {
  int i = 0;
  while (i < NKEYS - 2 && hour >= KEYS[i + 1].h) i++;
  const Key &a = KEYS[i], &b = KEYS[i + 1];
  float f = (hour - a.h) / (b.h - a.h);
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  for (int k = 0; k < 3; k++) {
    look.top[k] = lerp8(a.top[k], b.top[k], f);  look.mid[k]  = lerp8(a.mid[k],  b.mid[k],  f);
    look.hor[k] = lerp8(a.hor[k], b.hor[k], f);  look.tint[k] = lerp8(a.tint[k], b.tint[k], f);
  }
  look.stars = lerp8(a.stars, b.stars, f);
  for (int n = 0; n < KBANDS; n++) { uint8_t c[3]; skyAt(n / (float)(KBANDS - 1), c); bandCol[n] = rgb(c[0], c[1], c[2]); }
  for (int n = 0; n < LAND_COLORS; n++) { uint8_t c[3] = { pgm_read_byte(LAND_PAL + n * 3), pgm_read_byte(LAND_PAL + n * 3 + 1), pgm_read_byte(LAND_PAL + n * 3 + 2) }; landCol[n] = tinted(c, look.tint); }
  for (int n = 0; n < 4; n++) { uint8_t c[3] = { pgm_read_byte(CLOUD_PAL + n * 3), pgm_read_byte(CLOUD_PAL + n * 3 + 1), pgm_read_byte(CLOUD_PAL + n * 3 + 2) }; cloudCol[n] = tinted(c, look.tint); }
  uint8_t mt[3] = { (uint8_t)((510 + look.tint[0]) / 3), (uint8_t)((510 + look.tint[1]) / 3), (uint8_t)((510 + look.tint[2]) / 3) };  // mascot: only a third of the scene tint
  for (int n = 0; n < 7; n++) { uint8_t c[3] = { pgm_read_byte(MIMI_PAL + n * 3), pgm_read_byte(MIMI_PAL + n * 3 + 1), pgm_read_byte(MIMI_PAL + n * 3 + 2) }; mimCol[n] = tinted(c, mt); }
}

// ---------------------------------------------------------------- mood by hour
struct Mood { const char* name; float speed; uint16_t pauseMin, pauseMax; uint8_t hopChance; bool zzz, sparkle; uint16_t breathMs; };
static const Mood MOODS[] = {
  { "late night", 0,    0,    0,  0, true,  false, 2600 },   // asleep
  { "morning",    7, 2500, 6000,  0, true,  false, 2200 },   // sleepy
  { "afternoon", 14, 1200, 3200, 12, false, false, 1500 },   // okish
  { "evening",   12, 1500, 3800,  8, false, false, 1700 },   // okish
  { "night",     26,  400, 1200, 45, false, true,   800 },   // energetic
};
static int moodIndex(int hour) { return hour < 5 ? 0 : hour < 12 ? 1 : hour < 17 ? 2 : hour < 20 ? 3 : 4; }
static int curMood = -1;

// ---------------------------------------------------------------- 5x7 pixel font (+ tiny bitmaps), MSB = leftmost pixel
static const uint8_t G0[7] = {0b01110,0b10001,0b10001,0b10001,0b10001,0b10001,0b01110};
static const uint8_t G1[7] = {0b00100,0b01100,0b00100,0b00100,0b00100,0b00100,0b01110};
static const uint8_t G2[7] = {0b01110,0b10001,0b00001,0b00010,0b00100,0b01000,0b11111};
static const uint8_t G3[7] = {0b01110,0b10001,0b00001,0b00110,0b00001,0b10001,0b01110};
static const uint8_t G4[7] = {0b00010,0b00110,0b01010,0b10010,0b11111,0b00010,0b00010};
static const uint8_t G5[7] = {0b11111,0b10000,0b11110,0b00001,0b00001,0b10001,0b01110};
static const uint8_t G6[7] = {0b00110,0b01000,0b10000,0b11110,0b10001,0b10001,0b01110};
static const uint8_t G7[7] = {0b11111,0b00001,0b00010,0b00100,0b01000,0b01000,0b01000};
static const uint8_t G8[7] = {0b01110,0b10001,0b10001,0b01110,0b10001,0b10001,0b01110};
static const uint8_t G9[7] = {0b01110,0b10001,0b10001,0b01111,0b00001,0b00010,0b01100};
static const uint8_t GC[7] = {0b01110,0b10001,0b10000,0b10000,0b10000,0b10001,0b01110};
static const uint8_t GD[7] = {0b00000,0b00000,0b00000,0b11111,0b00000,0b00000,0b00000};   // '-'
static const uint8_t GK[7] = {0b0,0b0,0b1,0b0,0b1,0b0,0b0};                               // ':' (1 px wide)
static const uint8_t* const DIGITS[10] = {G0,G1,G2,G3,G4,G5,G6,G7,G8,G9};
static const uint8_t DEG[3]   = {0b010,0b101,0b010};
static const uint8_t ZZZ[5]   = {0b111,0b001,0b010,0b100,0b111};
static const uint8_t HEART[5] = {0b01010,0b11111,0b11111,0b01110,0b00100};
static const uint8_t SPARK[3] = {0b010,0b111,0b010};

// draw a w x h bitmap scaled by s; outline = 1 px border around every lit pixel (outline<0: none)
static void drawMask(const uint8_t* rows, int w, int h, int x, int y, int s, uint16_t fill, int32_t outline) {
  if (outline >= 0)
    for (int r = 0; r < h; r++) for (int c = 0; c < w; c++)
      if (rows[r] & (1 << (w - 1 - c))) fb.fillRect(x + c * s - 1, y + r * s - 1, s + 2, s + 2, (uint16_t)outline);
  for (int r = 0; r < h; r++) for (int c = 0; c < w; c++)
    if (rows[r] & (1 << (w - 1 - c))) fb.fillRect(x + c * s, y + r * s, s, s, fill);
}
static const uint8_t* glyphFor(char ch) { return ch >= '0' && ch <= '9' ? DIGITS[ch - '0'] : ch == 'C' ? GC : ch == ':' ? GK : GD; }
static int glyphW(char ch) { return ch == ':' ? 1 : 5; }
static int textWidth(const char* t, int s, int gap) { int w = 0; for (const char* p = t; *p; p++) w += glyphW(*p) * s + (p[1] ? gap : 0); return w; }

// ---------------------------------------------------------------- particles (zzz, sparkles, hearts)
struct Part { bool on; uint8_t type; float x, y, vx, vy; uint16_t age, life; };   // type: 0 zzz, 1 sparkle, 2 heart
static Part parts[14];
static void spawn(uint8_t type, float x, float y, float vx, float vy, uint16_t life) {
  for (auto& p : parts) if (!p.on) { p = { true, type, x, y, vx, vy, 0, life }; return; }
}

// ---------------------------------------------------------------- the mascot
enum PetState { P_IDLE, P_WALK, P_HOP };
struct Pet { float x = 40, fy = 140, tx = 40, ty = 140; int8_t dir = -1; PetState st = P_IDLE; uint32_t until = 0, hopStart = 0; } pet;
constexpr int PET_X0 = 2, PET_X1 = W - MIMI_W - 2, PET_Y0 = 126, PET_Y1 = 152;   // feet area on the grass
constexpr uint16_t HOP_MS = 520;
constexpr int TEMP_X1 = 64, TEMP_Y0 = 134;   // temperature text sits at x<64, below y=134: the mascot stays out of it
static inline bool inTempZone(float x, float fy) { return fy > TEMP_Y0 && x < TEMP_X1; }
static uint32_t nextZzz = 0, nextSpark = 0;

static void startHop(uint32_t now) { pet.st = P_HOP; pet.hopStart = now; }

static void decide(uint32_t now) {
  const Mood& m = MOODS[curMood];
  if ((int)random(100) < m.hopChance) { startHop(now); return; }
  for (int tries = 0; tries < 6; tries++) {
    float nx = random(PET_X0, PET_X1 + 1), ny = random(PET_Y0, PET_Y1 + 1);
    if (inTempZone(nx, ny)) ny = TEMP_Y0;
    if (fabsf(nx - pet.x) + fabsf(ny - pet.fy) >= 14 || tries == 5) { pet.tx = nx; pet.ty = ny; break; }
  }
  pet.st = P_WALK;
}

static void updatePet(uint32_t now, float dt) {
  const Mood& m = MOODS[curMood];
  if (pet.st == P_IDLE) {
    if (m.speed > 0 && now >= pet.until) decide(now);
  } else if (pet.st == P_WALK) {
    if (m.speed <= 0) { pet.st = P_IDLE; return; }
    float dx = pet.tx - pet.x, dy = pet.ty - pet.fy, d = sqrtf(dx * dx + dy * dy), step = m.speed * dt;
    if (fabsf(dx) > 1) pet.dir = dx > 0 ? 1 : -1;
    if (d <= step) { pet.x = pet.tx; pet.fy = pet.ty; pet.st = P_IDLE; pet.until = now + random(m.pauseMin, m.pauseMax + 1); }
    else { pet.x += dx / d * step; pet.fy += dy / d * step; if (inTempZone(pet.x, pet.fy)) pet.fy = TEMP_Y0; }
  } else if (now - pet.hopStart >= HOP_MS) {
    pet.st = P_IDLE; pet.until = now + 250 + random(0, 400);
  }
  // mood particles
  int px = (int)pet.x;
  if (m.zzz && pet.st == P_IDLE && now >= nextZzz) { nextZzz = now + 1500; spawn(0, px + (pet.dir > 0 ? -5 : MIMI_W + 1), pet.fy - MIMI_H + 12, 4, -7, 1500); }
  if (m.sparkle && now >= nextSpark) { nextSpark = now + 140; spawn(1, px + random(0, MIMI_W), pet.fy - random(8, MIMI_H), 0, -10, 520); }
}

static void drawPet(uint32_t now) {
  const Mood& m = MOODS[curMood];
  int hopOff = 0;
  if (pet.st == P_HOP) { float u = (now - pet.hopStart) / (float)HOP_MS; hopOff = (int)(40.0f * u * (1 - u) + 0.5f); }
  int bob = pet.st == P_WALK ? ((now / 150) & 1) : (sinf(now * 6.2832f / m.breathMs) > 0.5f ? 1 : 0);
  int px = (int)(pet.x + 0.5f), feet = (int)(pet.fy + 0.5f), py = feet - MIMI_H - hopOff - bob;
  // soft shadow on the grass
  int rx = 15 - hopOff / 3, ry = 3, cx = px + MIMI_W / 2, cy = feet - 1;
  for (int dy = -ry; dy <= ry; dy++) for (int dx = -rx; dx <= rx; dx++)
    if ((dx * dx) * (ry * ry) + (dy * dy) * (rx * rx) <= rx * rx * ry * ry && cx + dx >= 0 && cx + dx < W)
      fb.drawPixel(cx + dx, cy + dy, darken(fb.readPixel(cx + dx, cy + dy)));
  // sprite (source art faces left; mirror when walking right)
  bool flip = pet.dir > 0;
  for (int y = 0; y < MIMI_H; y++) for (int x = 0; x < MIMI_W; x++) {
    uint8_t i = pgm_read_byte(MIMI_IDX + y * MIMI_W + x);
    if (i) fb.drawPixel(px + (flip ? MIMI_W - 1 - x : x), py + y, mimCol[i]);
  }
}

static void updateDrawParts(float dt, bool draw, uint32_t now) {
  for (auto& p : parts) {
    if (!p.on) continue;
    if (!draw) {
      p.age += (uint16_t)(dt * 1000); if (p.age >= p.life) { p.on = false; continue; }
      p.x += p.vx * dt; p.y += p.vy * dt; if (p.type == 0) p.x += sinf(p.age / 220.0f) * 0.25f;
    } else {
      int x = (int)p.x, y = (int)p.y;
      if (p.type == 0)      drawMask(ZZZ, 3, 5, x, y, 1, CREAM, NAVY);
      else if (p.type == 1) { if ((now / 80 + p.age) & 1) drawMask(SPARK, 3, 3, x, y, 1, rgb(255, 232, 120), -1); else fb.drawPixel(x + 1, y + 1, CREAM); }
      else                  drawMask(HEART, 5, 5, x, y, 1, rgb(255, 90, 120), NAVY);
    }
  }
}

// ---------------------------------------------------------------- scene
constexpr int NSTARS = 26, NSHIM = 9;
static uint8_t starX[NSTARS], starY[NSTARS], starPh[NSTARS];
static uint8_t shimX[NSHIM], shimY[NSHIM];
struct CloudSt { const uint8_t* d; uint8_t w, h; float x, y, v; };
static CloudSt clouds[3] = {
  { CLOUD0_IDX, CLOUD0_W, CLOUD0_H,  18, 12, 2.5f },
  { CLOUD1_IDX, CLOUD1_W, CLOUD1_H,  78, 26, 4.0f },
  { CLOUD2_IDX, CLOUD2_W, CLOUD2_H,  48, 56, 3.0f },
};
static const uint8_t BAYER[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
static uint16_t rowBuf[W];

static void drawSky() {
  for (int y = 0; y < LAND_Y0; y++) {
    float lv = (float)y / (LAND_Y0 - 1) * (KBANDS - 1); int i = (int)lv;
    if (i >= KBANDS - 1) { fb.drawFastHLine(0, y, W, bandCol[KBANDS - 1]); continue; }
    int thr = (int)((lv - i) * 16);
    if (thr == 0) { fb.drawFastHLine(0, y, W, bandCol[i]); continue; }
    for (int x = 0; x < W; x++) rowBuf[x] = BAYER[y & 3][x & 3] < thr ? bandCol[i + 1] : bandCol[i];
    fb.pushImage(0, y, W, 1, rowBuf);
  }
}

static void drawStars(uint32_t now) {
  int n = (NSTARS * look.stars) / 255;
  for (int i = 0; i < n; i++) {
    float b = 0.5f + 0.5f * sinf(now / 450.0f + starPh[i] * 0.05f);
    uint8_t v = 110 + (uint8_t)(145 * b);
    fb.drawPixel(starX[i], starY[i], rgb(v, v, 255 - (255 - v) / 3));
    if (b > 0.85f && (i % 3) == 0) {   // bright twinkle: little plus
      uint16_t c = rgb(150, 150, 215);
      fb.drawPixel(starX[i] - 1, starY[i], c); fb.drawPixel(starX[i] + 1, starY[i], c);
      fb.drawPixel(starX[i], starY[i] - 1, c); fb.drawPixel(starX[i], starY[i] + 1, c);
    }
  }
}

static void drawSunMoon(float hour) {
  const float rise = 5.5f, set = 18.8f;
  bool day = hour >= rise && hour < set;
  float p = day ? (hour - rise) / (set - rise) : ((hour >= set ? hour - set : hour + 24 - set) / (24 - set + rise));
  float alt = sinf(p * 3.14159f);
  int sx = (int)(8 + 112 * p), sy = (int)((LAND_Y0 - 2) - alt * 58);
  if (day) {
    float w = alt * 2.2f; if (w > 1) w = 1;                       // low sun = orange, high sun = yellow
    fb.fillCircle(sx, sy, 6, rgb(lerp8(255, 255, w), lerp8(150, 226, w), lerp8(70, 110, w)));
    fb.fillCircle(sx, sy, 4, rgb(255, lerp8(200, 244, w), lerp8(120, 175, w)));
  } else {
    for (int dy = -6; dy <= 6; dy++) for (int dx = -6; dx <= 6; dx++)    // crescent = disc minus shifted disc
      if (dx * dx + dy * dy <= 25 && (dx - 3) * (dx - 3) + (dy + 2) * (dy + 2) > 20) fb.drawPixel(sx + dx, sy + dy, rgb(238, 236, 208));
  }
}

static void drawClouds() {
  for (auto& c : clouds) {
    for (int y = 0; y < c.h; y++) for (int x = 0; x < c.w; x++) {
      uint8_t i = pgm_read_byte(c.d + y * c.w + x); int sx = (int)c.x + x;
      if (i && sx >= 0 && sx < W) fb.drawPixel(sx, (int)c.y + y, cloudCol[i]);
    }
  }
}

static void drawLand(uint32_t now) {
  for (int y = 0; y < LAND_H; y++) {
    const uint8_t* src = LAND_IDX + y * W;
    for (int x = 0; x < W; x++) rowBuf[x] = landCol[pgm_read_byte(src + x)];
    fb.pushImage(0, LAND_Y0 + y, W, 1, rowBuf);
  }
  uint8_t white[3] = {255, 255, 255}; uint16_t sh = tinted(white, look.tint);   // sparkle on the water
  for (int i = 0; i < NSHIM; i++) if (((now / 380) + i) % 3 == 0) fb.drawPixel(shimX[i], shimY[i], sh);
}

// ---------------------------------------------------------------- HUD
static float tempC = NAN; static uint32_t nextDht = 0;

// 5x7 lowercase font (same one the music / focus screens use), for the date line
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

static const uint8_t* fontGlyph(char c) {
  if (c >= 'a' && c <= 'z') return FONT[c - 'a'];
  if (c >= '0' && c <= '9') return FONT[26 + c - '0'];
  switch (c) { case ':': return FONT[36]; case '.': return FONT[37]; case '-': return FONT[38]; case '!': return FONT[39];
               case '?': return FONT[40]; case ',': return FONT[41]; case '\'': return FONT[42]; case '%': return FONT[43]; }
  return nullptr;                                           // space / unknown
}
static void drawDate() {
  if (!timeSynced) return;
  static const char* DAYS = "sunmontuewedthufrisat"; static const char* MONS = "janfebmaraprmayjunjulaugsepoctnovdec";
  int64_t days = (int64_t)(nowSec() / 86400ULL); int y, m, d; civilFromDays(days, y, m, d);
  int wd = (int)((days + 4) % 7);                    // 1970-01-01 was a Thursday; 0 = sunday
  char t[16]; snprintf(t, sizeof t, "%.3s %d %.3s", DAYS + wd * 3, d, MONS + (m - 1) * 3);
  int w = 0; for (const char* p = t; *p; p++) w += (*p == ' ') ? 6 : 11;
  int x = (W - (w - 1)) / 2;
  for (const char* p = t; *p; p++) {
    if (*p == ' ') { x += 6; continue; }
    const uint8_t* g = fontGlyph(*p); if (g) drawMask(g, 5, 7, x, 19, 2, CREAM, NAVY);
    x += 11;
  }
}

// ---------------------------------------------------------------- BLE time sync
#define BLE_NAME  "Spookify"
#define SVC_UUID  "5b8d0001-6e1a-4c3b-9f0e-7a1d2c3b4e5f"
#define TIME_UUID "5b8d0002-6e1a-4c3b-9f0e-7a1d2c3b4e5f"
static volatile bool bleConnected = false, pendFlag = false; static char pendBuf[40]; static volatile size_t pendLen = 0;
static bool parseTime(const char* b, size_t n) {     // text "YYYY-MM-DD HH:MM:SS" or 7 raw bytes
  int Y, Mo, D, h, mi, sec;
  if (n >= 19) { char t[24]; memcpy(t, b, 19); t[19] = 0; if (sscanf(t, "%d-%d-%d %d:%d:%d", &Y, &Mo, &D, &h, &mi, &sec) == 6) return setDateTime(Y, Mo, D, h, mi, sec); }
  if (n == 7) return setDateTime((uint8_t)b[0] | ((uint8_t)b[1] << 8), (uint8_t)b[2], (uint8_t)b[3], (uint8_t)b[4], (uint8_t)b[5], (uint8_t)b[6]);
  return false;
}
class SrvCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { bleConnected = true; }
  void onDisconnect(BLEServer*) override { bleConnected = false; BLEDevice::startAdvertising(); }
};
class TimeCb : public BLECharacteristicCallbacks {   // runs on the BLE task: only copy the data, the loop applies it
  void onWrite(BLECharacteristic* c) override {
    auto v = c->getValue(); size_t n = v.length(); if (n >= sizeof pendBuf) n = sizeof pendBuf - 1;
    memcpy(pendBuf, v.c_str(), n); pendBuf[n] = 0; pendLen = n; pendFlag = true;
  }
};
static void bleBegin() {
  BLEDevice::init(BLE_NAME);
  BLEServer* srv = BLEDevice::createServer(); srv->setCallbacks(new SrvCb());
  BLEService* svc = srv->createService(SVC_UUID);
  BLECharacteristic* ch = svc->createCharacteristic(TIME_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  ch->setCallbacks(new TimeCb()); svc->start();
  BLEAdvertising* adv = BLEDevice::getAdvertising(); adv->addServiceUUID(SVC_UUID); adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.println("BLE advertising as \"" BLE_NAME "\"");
}
static void blePoll() {
  if (!pendFlag) return;
  char b[40]; size_t n = pendLen; memcpy(b, pendBuf, n + 1); pendFlag = false;
  if (parseTime(b, n)) { int y, m, d; civilFromDays((int64_t)(nowSec() / 86400ULL), y, m, d); uint32_t sod = secOfDay(); Serial.printf("BLE time set: %.3s %04d-%02d-%02d %02d:%02d:%02d\n", "sunmontuewedthufrisat" + 3 * (int)(((int64_t)(nowSec() / 86400ULL) + 4) % 7), y, m, d, (int)(sod / 3600), (int)(sod / 60 % 60), (int)(sod % 60)); }
  else Serial.printf("BLE time write ignored (%u bytes); send YYYY-MM-DD HH:MM:SS\n", (unsigned)n);
}
static void drawBtIcon(uint32_t now) {
  static const uint8_t BT[7] = {0b00100, 0b00110, 0b10101, 0b01110, 0b10101, 0b00110, 0b00100};
  if (bleConnected) drawMask(BT, 5, 7, 119, 5, 1, rgb(110, 180, 255), NAVY);
  else if ((now / 700) % 2 == 0) drawMask(BT, 5, 7, 119, 5, 1, rgb(190, 190, 205), NAVY);   // blinks while waiting for a phone
}

static void drawClock(uint32_t sod) {
  int h = (sod / 3600) % 12; if (h == 0) h = 12;
  int m = (sod / 60) % 60; bool colon = ((sod % 2) == 0) || TIME_SCALE > 1.5f;
  char t[8]; snprintf(t, sizeof t, "%d:%02d", h, m);
  const int s = 5, gap = 4;
  int x = (W - textWidth(t, s, gap)) / 2, y = 37;
  for (const char* p = t; *p; p++) {
    if (*p == ':') { if (colon) drawMask(GK, 1, 7, x, y, s, CREAM, NAVY); }
    else drawMask(glyphFor(*p), 5, 7, x, y, s, CREAM, NAVY);
    x += glyphW(*p) * s + gap;
  }
}

static void drawTemp() {
  // thermometer icon
  const int ix = 5, iy = 140;
  for (int r = 0; r < 12; r++) for (int c = 0; c < 5; c++) {
    bool glass = (r < 8 && c >= 1 && c <= 3) || (r >= 8 && r <= 10) || (r == 11 && c >= 1 && c <= 3);
    if (glass) fb.fillRect(ix + c - 1, iy + r - 1, 3, 3, NAVY);
  }
  for (int r = 0; r < 12; r++) for (int c = 0; c < 5; c++) {
    bool glass = (r < 8 && c >= 1 && c <= 3) || (r >= 8 && r <= 10) || (r == 11 && c >= 1 && c <= 3);
    bool red = (r >= 3 && r < 8 && c == 2) || (r >= 8 && r <= 10 && c >= 1 && c <= 3);
    if (glass) fb.drawPixel(ix + c, iy + r, red ? rgb(228, 64, 56) : CREAM);
  }
  // "27°C" (or "--°C" until the first good DHT11 reading)
  char t[6];
  if (isnan(tempC)) snprintf(t, sizeof t, "--"); else { int v = (int)roundf(tempC); if (v < 0) v = 0; if (v > 99) v = 99; snprintf(t, sizeof t, "%d", v); }
  int x = 16, y = 138;
  for (const char* p = t; *p; p++) { drawMask(glyphFor(*p), 5, 7, x, y, 2, CREAM, NAVY); x += 12; }
  drawMask(DEG, 3, 3, x, y, 2, CREAM, NAVY); x += 8;
  drawMask(GC, 5, 7, x, y, 2, CREAM, NAVY);
}

// ---------------------------------------------------------------- input
static bool touchDown = false, holdFired = false; static uint32_t touchStart = 0;
static char sbuf[28]; static uint8_t slen = 0;

static void nextPeriod(uint32_t sod) {            // demo: jump to the start of the next time-of-day
  static const int starts[5] = {0, 5, 12, 17, 20};
  int h = sod / 3600, next = 0;
  for (int i = 0; i < 5; i++) if (starts[i] > h) { next = starts[i]; break; }
  setClock(next, 0, 0);
  Serial.printf("Time jumped to %02d:00\n", next);
}

static void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (slen >= 5 && (sbuf[0] == 'T' || sbuf[0] == 't')) {
        int hh = (sbuf[1] - '0') * 10 + (sbuf[2] - '0'), mm = (sbuf[3] - '0') * 10 + (sbuf[4] - '0');
        if (hh >= 0 && hh < 24 && mm >= 0 && mm < 60) { setClock(hh, mm, 0); Serial.printf("Time set to %02d:%02d\n", hh, mm); }
      }
      if (slen >= 20 && (sbuf[0] == 'S' || sbuf[0] == 's')) {
        if (parseTime(sbuf + 1, slen - 1)) Serial.println("Date and time set"); else Serial.println("Use: S2026-12-24 14:10:05");
      }
      slen = 0;
    } else if (slen < sizeof sbuf - 1) sbuf[slen++] = c;
    sbuf[slen] = 0;
  }
}

static void handleTouch(uint32_t now, uint32_t sod) {
  bool t = digitalRead(PIN_TOUCH) == HIGH;
  if (t && !touchDown) { touchDown = true; touchStart = now; holdFired = false; }
  if (t && touchDown && !holdFired && now - touchStart >= 1000) { holdFired = true; nextPeriod(sod); }
  if (!t && touchDown) {
    touchDown = false;
    if (!holdFired && now - touchStart >= 30) { startHop(now); spawn(2, pet.x + MIMI_W / 2 - 2, pet.fy - MIMI_H - 8, 0, -16, 900); }
  }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT);
  dht.begin();
  tft.init(); tft.setRotation(0); tft.fillScreen(TFT_BLACK);
  fb.setColorDepth(16);
  if (!fb.createSprite(W, H)) { Serial.println("Out of memory for the frame buffer"); while (true) delay(1000); }
  fb.setSwapBytes(true);
  randomSeed(micros());

  // start the clock at the time this sketch was compiled ("hh:mm:ss")
  const char* ct = __TIME__;
  setClock((ct[0] - '0') * 10 + (ct[1] - '0'), (ct[3] - '0') * 10 + (ct[4] - '0'), (ct[6] - '0') * 10 + (ct[7] - '0'));

  uint32_t seed = 12345;
  auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (uint8_t)(seed >> 24); };
  for (int i = 0; i < NSTARS; i++) { starX[i] = 2 + rnd() % 124; starY[i] = 2 + rnd() % 54; starPh[i] = rnd(); }
  for (int i = 0; i < NSHIM; i++) { shimX[i] = 4 + rnd() % 120; shimY[i] = 82 + rnd() % 9; }
  pet.x = 66; pet.fy = 134; pet.tx = pet.x; pet.ty = pet.fy;
  bleBegin();
  Serial.println("Spookify home + BLE ready. Send the time over BLE (see header), or T0830 / S2026-12-24 14:10:05 on serial.");
}

void loop() {
  static uint32_t lastFrame = 0, lastLook = 0xFFFFFFFF; uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  float dt = (now - lastFrame) / 1000.0f; if (dt > 0.2f) dt = 0.2f; lastFrame = now;

  handleSerial();
  blePoll();
  keepClockFresh();
  uint32_t sod = secOfDay();
  float hour = sod / 3600.0f;
  handleTouch(now, sod);

  int mi = moodIndex(sod / 3600);
  if (mi != curMood) { curMood = mi; Serial.printf("Mood: %s\n", MOODS[mi].name); }
  if (now - lastLook >= 500 || lastLook == 0xFFFFFFFF) { lastLook = now; updateLook(hour); }
  if (now >= nextDht) { nextDht = now + 3000; float v = dht.readTemperature(); if (!isnan(v)) tempC = v; }

  // update
  for (auto& c : clouds) { c.x += c.v * dt; if (c.x > W) c.x = -c.w; }
  updatePet(now, dt);
  updateDrawParts(dt, false, now);

  // draw (back to front)
  drawSky();
  drawStars(now);
  drawSunMoon(hour);
  drawClouds();
  drawLand(now);
  drawPet(now);
  updateDrawParts(dt, true, now);
  drawDate();
  drawClock(sod);
  drawTemp();
  drawBtIcon(now);
  fb.pushSprite(0, 0);
}
