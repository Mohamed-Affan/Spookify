// =============================================================================
//  Spookify - Song test v1   (ESP32 Dev Module + 1.8" ST7735 + TTP223 touch + buzzer)
//
//  A separate test sketch for the MUSIC SCREEN. It does not touch the home screen.
//  There is no phone / BLE yet, so a small built-in "song" plays instead
//  (fake audio: a beat clock + lyrics timeline + a short buzzer melody).
//  Everything on screen reacts to that beat, so you can judge the look on real hardware.
//
//  What you see (landscape, 160x128 - the TFT is mounted sideways):
//    * neon night-city background (static image in song_assets.h)
//    * Mimikyu with pink headphones: hops, squashes on the beat and sways side to side;
//      it only idles (gentle breathing) when paused. Music notes float up on the beat.
//    * equalizer: 25 bars that follow the beat (kick = low bars, hi-hat = high bars),
//      with falling white peak caps. They sink when paused.
//    * back / play-pause / next buttons, progress bar, elapsed + total time
//    * lyrics: previous line (dim), current line (karaoke: sung part pink), next line (dim)
//
//  Controls
//    touch: tap = play / pause      double tap = back (restart, or previous track if < 3 s in)
//           hold 0.8 s = next track
//    serial (115200): n = next, p = back, space = play/pause, m = mute buzzer
//
//  Needs: TFT_eSPI (User_Setup.h as in the README). No other library.
//  Pins: touch 33, buzzer 25 (see README / CLAUDE.md). Assets: song_assets.h
//  (made by tools/make_music_assets.py). Lyrics here are original placeholder text.
// =============================================================================
#include <TFT_eSPI.h>
#include <math.h>
#include "song_assets.h"

// ---- pins ----
constexpr uint8_t PIN_TOUCH  = 33;   // TTP223 OUT
constexpr uint8_t PIN_BUZZER = 25;   // buzzer +

// ---- tuning ----
#define TFT_ROTATION 1               // landscape. If the picture is upside-down use 3
#define USE_BUZZER   1               // 1 = play the little melody on the buzzer, 0 = silent (screen only)
constexpr uint16_t FRAME_MS = 40;    // 25 fps
constexpr int W = 160, H = 128;

TFT_eSPI tft;
TFT_eSprite fb(&tft);                // off-screen frame buffer, pushed once per frame (no flicker)

// ---------------------------------------------------------------- helpers
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint8_t lerp8(uint8_t a, uint8_t b, float f) { return (uint8_t)(a + (b - a) * f + 0.5f); }
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

const uint16_t C_PINK = rgb(255, 70, 160), C_PINK_L = rgb(255, 140, 205), C_LYRIC_PINK = rgb(255, 120, 200);
const uint16_t C_WHITE = rgb(255, 255, 255), C_CREAM = rgb(255, 250, 224), C_DIM = rgb(128, 116, 190);
const uint16_t C_TIME = rgb(160, 150, 215), C_OUTL = rgb(6, 4, 26), C_TRACK = rgb(70, 56, 130);

// ---------------------------------------------------------------- 5x7 lowercase pixel font
// each glyph = 7 rows, bit 4 = leftmost pixel. a-z, 0-9, ':' '.' '-'
static const uint8_t FONT[39][7] = {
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
};
static const uint8_t* glyph(char c) {
  if (c >= 'a' && c <= 'z') return FONT[c - 'a'];
  if (c >= '0' && c <= '9') return FONT[26 + c - '0'];
  if (c == ':') return FONT[36];
  if (c == '.') return FONT[37];
  if (c == '-') return FONT[38];
  return nullptr;                                           // space / unknown
}
// text with a 1 px dark outline so it stays readable over the busy city. colors[] = per-character colours (optional)
static void drawText(const char* s, int x, int y, uint16_t col, const uint16_t* colors = nullptr) {
  for (int pass = 0; pass < 2; pass++) {
    for (int n = 0; s[n]; n++) {
      const uint8_t* g = glyph(s[n]); if (!g) continue;
      uint16_t c = colors ? colors[n] : col;
      for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) {
        if (!(g[r] & (1 << (4 - k)))) continue;
        int px = x + n * 6 + k, py = y + r;
        if (pass == 0) { for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) if (dx || dy) fb.drawPixel(px + dx, py + dy, C_OUTL); }
        else fb.drawPixel(px, py, c);
      }
    }
  }
}

// ---------------------------------------------------------------- the built-in "songs" (original placeholder lyrics)
struct Line  { uint32_t startMs; const char* text; };
struct Track {
  const char* name; uint16_t bpm; uint32_t lenMs;
  const Line* lines; uint8_t nLines;
  uint16_t melody[16];               // one note per eighth (Hz, 0 = rest): 2 bars of 4/4
};
static const Line LINES_A[] = {
  {2000, "city lights up"}, {6000, "feel the beat"}, {10000, "hold on tight"}, {14000, "dance with me"},
  {18000, "neon bay glow"}, {22000, "dream out loud"}, {26000, "never stop"}, {30000, "feel the beat"},
};
static const Line LINES_B[] = {
  {2000, "midnight drive"}, {6500, "radio on low"}, {11000, "windows down"}, {15500, "stars above"},
  {20000, "take me home"}, {24500, "one more song"}, {29000, "fade away"},
};
static const Track TRACKS[] = {
  {"neon bay",  120, 36000, LINES_A, 8, {440,0,330,0,392,330,262,0, 440,0,523,0,392,330,294,0}},
  {"moon walk",  96, 34000, LINES_B, 7, {262,0,0,330,0,392,0,330, 294,0,0,349,0,440,0,349}},
};
constexpr int NTRACKS = sizeof(TRACKS) / sizeof(TRACKS[0]);

// ---------------------------------------------------------------- player state
static int      trackIdx = 0;
static bool     playing = true;
static float    songMs = 0;
static bool     muted = false;
static uint32_t flashUntil[3] = {0, 0, 0};          // button press feedback: 0 back, 1 play, 2 next
static uint16_t barCol[20];
static float    barH[25], barCap[25];

// ---------------------------------------------------------------- buzzer (non-blocking)
static uint32_t buzzOffAt = 0; static int lastStep = -1;
static void buzzTone(int f) {
#if USE_BUZZER
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_BUZZER, f);
#else
  ledcWriteTone(0, f);
#endif
#else
  (void)f;
#endif
}

// ---------------------------------------------------------------- controls
static void flash(int b) { flashUntil[b] = millis() + 160; }
static void startTrack(int i) { trackIdx = (i + NTRACKS) % NTRACKS; songMs = 0; lastStep = -1; buzzTone(0); Serial.printf("track: %s\n", TRACKS[trackIdx].name); }
static void doNext()  { flash(2); playing = true; startTrack(trackIdx + 1); }
static void doBack()  { flash(0); if (songMs > 3000) startTrack(trackIdx); else startTrack(trackIdx - 1); }
static void doToggle() { flash(1); playing = !playing; if (!playing) buzzTone(0); Serial.println(playing ? "play" : "pause"); }

static void handleTouch(uint32_t now) {
  static bool down = false, holdDone = false, pending = false; static uint32_t downAt = 0, tapAt = 0;
  bool t = digitalRead(PIN_TOUCH) == HIGH;
  if (t && !down) { down = true; downAt = now; holdDone = false; }
  if (down && t && !holdDone && now - downAt >= 800) { holdDone = true; pending = false; doNext(); }          // hold = next
  if (!t && down) {
    down = false;
    if (!holdDone && now - downAt < 600) {
      if (pending && now - tapAt < 450) { pending = false; doBack(); }                                       // double tap = back
      else { pending = true; tapAt = now; }
    }
  }
  if (pending && !down && now - tapAt >= 450) { pending = false; doToggle(); }                               // single tap = play/pause
}
static void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'n') doNext(); else if (c == 'p') doBack(); else if (c == ' ') doToggle();
    else if (c == 'm') { muted = !muted; if (muted) buzzTone(0); Serial.println(muted ? "muted" : "buzzer on"); }
  }
}

// ---------------------------------------------------------------- music notes drifting up from the mascot
struct Note { float x, y, vx, vy, life; uint8_t col; bool on; };
static Note notes[6];
static const uint8_t NOTE_GLYPH[7] = {0b00110, 0b00101, 0b00101, 0b00100, 0b01100, 0b11100, 0b01000};
static void spawnNote() {
  for (auto& n : notes) if (!n.on) {
    n.on = true; n.x = 112 + random(0, 30); n.y = 62 + random(0, 8); n.vx = (random(0, 100) - 50) / 90.0f; n.vy = -(22 + random(0, 16)) / 1.0f;
    n.life = 1.5f; n.col = random(0, 3); return;
  }
}
static void drawNotes(float dt) {
  const uint16_t cols[3] = {rgb(255, 230, 130), rgb(130, 235, 255), rgb(255, 150, 210)};
  for (auto& n : notes) if (n.on) {
    n.life -= dt; n.x += (n.vx + sinf(n.life * 6.0f) * 0.5f) * dt * 25; n.y += n.vy * dt;
    if (n.life <= 0 || n.y < 2) { n.on = false; continue; }
    for (int r = 0; r < 7; r++) for (int k = 0; k < 5; k++) if (NOTE_GLYPH[r] & (1 << (4 - k))) fb.drawPixel((int)n.x + k, (int)n.y + r, cols[n.col]);
  }
}

// ---------------------------------------------------------------- mascot (sprite from song_assets.h, scaled with nearest neighbour for squash/stretch)
static void drawMascot(int centerX, int bottomY, int dw, int dh) {
  int x0 = centerX - dw / 2, y0 = bottomY - dh;
  for (int dy = 0; dy < dh; dy++) {
    int sy = dy * SONG_MIMI_H / dh;
    for (int dx = 0; dx < dw; dx++) {
      int sx = dx * SONG_MIMI_W / dw;
      uint8_t ix = SONG_MIMI_IDX[sy * SONG_MIMI_W + sx];
      if (ix) fb.drawPixel(x0 + dx, y0 + dy, SONG_MIMI_PAL[ix]);
    }
  }
}

// ---------------------------------------------------------------- UI pieces
static void drawSkip(int cx, int cy, uint16_t c, bool left) {
  if (left) {
    for (int y = -4; y <= 4; y++) { fb.drawPixel(cx - 5, cy + y, c); fb.drawPixel(cx - 4, cy + y, c); }
    for (int col = 0; col < 6; col++) { int half = (col * 4) / 5; for (int j = -half; j <= half; j++) fb.drawPixel(cx - 2 + col, cy + j, c); }
  } else {
    for (int y = -4; y <= 4; y++) { fb.drawPixel(cx + 4, cy + y, c); fb.drawPixel(cx + 5, cy + y, c); }
    for (int col = 0; col < 6; col++) { int half = ((5 - col) * 4) / 5; for (int j = -half; j <= half; j++) fb.drawPixel(cx - 3 + col, cy + j, c); }
  }
}
static void drawControls(uint32_t now) {
  drawSkip(23, 17, flashUntil[0] > now ? C_PINK : C_CREAM, true);
  drawSkip(79, 17, flashUntil[2] > now ? C_PINK : C_CREAM, false);
  bool fl = flashUntil[1] > now;
  for (int y = -8; y <= 8; y++) for (int x = -8; x <= 8; x++) {
    int d = x * x + y * y; if (d > 64) continue;
    fb.drawPixel(51 + x, 17 + y, fl ? C_WHITE : (d <= 56 ? C_PINK : C_PINK_L));
  }
  uint16_t ic = fl ? C_PINK : C_WHITE;
  if (playing) { fb.fillRect(48, 12, 2, 10, ic); fb.fillRect(53, 12, 2, 10, ic); }
  else for (int col = 0; col < 6; col++) { int half = 5 - col; for (int j = -half; j <= half; j++) fb.drawPixel(49 + col, 17 + j, ic); }
}
static void drawProgress(const Track& tr) {
  float f = clampf(songMs / (float)tr.lenMs, 0, 1);
  int fillX = 10 + (int)(f * 82);
  fb.fillRect(10, 31, 83, 2, C_TRACK);
  if (fillX > 10) fb.fillRect(10, 31, fillX - 10 + 1, 2, C_PINK);
  for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if (x * x + y * y <= 5) fb.drawPixel(fillX + x, 31 + y, C_WHITE);
  char a[16], b[16]; int es = (int)(songMs / 1000), ts = (int)(tr.lenMs / 1000);
  snprintf(a, sizeof a, "%d:%02d", es / 60, es % 60); snprintf(b, sizeof b, "%d:%02d", ts / 60, ts % 60);
  drawText(a, 10, 37, C_TIME); drawText(b, 69, 37, C_TIME);
}
static void drawLyrics(const Track& tr) {
  int cur = -1;
  for (int i = 0; i < tr.nLines; i++) if (songMs >= tr.lines[i].startMs) cur = i;
  const char* prev; const char* now; const char* next; bool intro = (cur < 0);
  if (intro) { prev = "now playing"; now = tr.name; next = tr.lines[0].text; }
  else { prev = cur > 0 ? tr.lines[cur - 1].text : ""; now = tr.lines[cur].text; next = cur + 1 < tr.nLines ? tr.lines[cur + 1].text : ""; }
  drawText(prev, 10, 52, C_DIM);
  int len = strlen(now), sung = len;
  if (!intro) {
    uint32_t end = (cur + 1 < tr.nLines) ? tr.lines[cur + 1].startMs : tr.lenMs;
    float dur = (float)(end - tr.lines[cur].startMs); if (dur > 4000) dur = 4000;
    sung = (int)(clampf((songMs - tr.lines[cur].startMs) / (dur * 0.8f), 0, 1) * len + 0.5f);
  }
  uint16_t cols[24];
  for (int i = 0; i < len && i < 23; i++) cols[i] = (intro ? C_WHITE : (i < sung ? C_LYRIC_PINK : C_WHITE));
  cols[len < 23 ? len : 23] = 0;
  drawText(now, 10, 64, C_WHITE, cols);
  if (!intro && sung > 0) fb.fillRect(10, 73, sung * 6 - 1, 1, C_LYRIC_PINK);
  drawText(next, 10, 78, C_DIM);
}

// ---------------------------------------------------------------- equalizer (driven by the beat clock)
static void updateBars(float beatPos, bool on) {
  float ph = beatPos - floorf(beatPos);
  float kick = powf(1.0f - ph, 3.0f);
  float e = beatPos * 2.0f; float hat = powf(1.0f - (e - floorf(e)), 2.5f);
  float gain = 0.85f + 0.15f * sinf(songMs * 0.0007f);
  for (int i = 0; i < 25; i++) {
    float band = i / 24.0f;
    float wob = 0.5f + 0.5f * sinf(songMs * 0.004f * (1.0f + i * 0.37f) + i * 1.7f);
    float target = 1.5f;
    if (on) target = (2.0f + wob * 6.0f * (1.0f - fabsf(band - 0.5f)) + kick * 15.0f * (1.1f - band * 0.8f) + hat * 9.0f * band) * gain;
    target = clampf(target, 1, 19);
    if (target > barH[i]) barH[i] += (target - barH[i]) * 0.95f; else { barH[i] -= 1.1f; if (barH[i] < target) barH[i] = target; }
    if (barH[i] > barCap[i]) barCap[i] = barH[i]; else { barCap[i] -= 0.25f; if (barCap[i] < barH[i]) barCap[i] = barH[i]; }
  }
}
static void drawBars() {
  for (int i = 0; i < 25; i++) {
    int x0 = 5 + i * 6, h = (int)(barH[i] + 0.5f);
    for (int y = 0; y < h; y++) fb.fillRect(x0, H - 2 - y, 5, 1, barCol[y < 19 ? y : 19]);
    int cap = (int)(barCap[i] + 0.5f);
    fb.fillRect(x0, H - 2 - cap - 1, 5, 1, C_WHITE);
  }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH, INPUT);
#if USE_BUZZER
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, 2000, 8);
#else
  ledcSetup(0, 2000, 8); ledcAttachPin(PIN_BUZZER, 0);
#endif
#endif
  tft.init(); tft.setRotation(TFT_ROTATION); tft.fillScreen(TFT_BLACK);
  fb.setColorDepth(16);
  if (!fb.createSprite(W, H)) { Serial.println("Out of memory for the frame buffer"); while (true) delay(1000); }
  fb.setSwapBytes(true);
  randomSeed(micros());
  for (int i = 0; i < 20; i++) { float f = i / 19.0f; barCol[i] = rgb(lerp8(255, 90, f), lerp8(70, 236, f), lerp8(170, 255, f)); }
  for (int i = 0; i < 25; i++) { barH[i] = 2; barCap[i] = 3; }
  startTrack(0);
  Serial.println("Spookify song test v1 ready. tap = play/pause, double tap = back, hold = next. Serial: n p space m");
}

void loop() {
  static uint32_t lastFrame = 0, lastBeat = 0xFFFFFFFF; uint32_t now = millis();
  if (now - lastFrame < FRAME_MS) return;
  float dt = (now - lastFrame) / 1000.0f; if (dt > 0.2f) dt = 0.2f; lastFrame = now;

  handleTouch(now); handleSerial();
  const Track& tr = TRACKS[trackIdx];
  if (playing) { songMs += dt * 1000.0f; if (songMs >= tr.lenMs) { startTrack(trackIdx + 1); } }
  const Track& T = TRACKS[trackIdx];
  float beatMs = 60000.0f / T.bpm, beatPos = songMs / beatMs, ph = beatPos - floorf(beatPos);
  uint32_t beatNo = (uint32_t)beatPos;

  // buzzer melody: one note per eighth, 60% gate so notes are separated
#if USE_BUZZER
  if (playing && !muted) {
    int step = (int)(songMs / (beatMs / 2.0f));
    if (step != lastStep) { lastStep = step; int f = T.melody[step & 15]; if (f) { buzzTone(f); buzzOffAt = now + (uint32_t)(beatMs / 2.0f * 0.6f); } }
  }
  if (buzzOffAt && now >= buzzOffAt) { buzzTone(0); buzzOffAt = 0; }
#endif
  if (playing && beatNo != lastBeat) { lastBeat = beatNo; spawnNote(); }

  updateBars(beatPos, playing);

  // ---- draw
  fb.pushImage(0, 0, SONG_BG_W, SONG_BG_H, (uint16_t*)SONG_BG);
  drawBars();

  int lift = 0, squash = 0, sway = 0;
  if (playing) {
    float amp = (beatNo % 4 == 0) ? 6.0f : 4.0f;                      // bigger hop on the first beat of each bar
    lift = (int)(amp * sinf(PI * ph) + 0.5f);                         // up in the middle of the beat, lands on the beat
    float kick = powf(1.0f - ph, 3.0f); squash = kick > 0.6f ? 3 : (kick > 0.3f ? 1 : 0);
    sway = (int)(2.0f * sinf(PI * beatPos) + (sinf(PI * beatPos) > 0 ? 0.5f : -0.5f));   // head-bob left/right
  } else {
    squash = sinf(now / 600.0f) > 0.7f ? 1 : 0;                       // idle: slow breathing
  }
  int dw = SONG_MIMI_W + squash, dh = SONG_MIMI_H - squash + (lift > 4 ? 1 : 0);
  drawMascot(SONG_MIMI_X + SONG_MIMI_W / 2 + sway, SONG_MIMI_Y + SONG_MIMI_H - lift, dw, dh);
  drawNotes(dt);

  drawControls(now); drawProgress(T); drawLyrics(T);
  fb.pushSprite(0, 0);
}
