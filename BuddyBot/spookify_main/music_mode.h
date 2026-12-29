// =============================================================================
//  music_mode.h - MUSIC mode (bot turned right, landscape). Ported from song_testv1.ino into namespace `music`.
//  Fake song (no BLE yet): beat clock -> mascot hops, equalizer, lyrics. Touch: tap = play/pause, double tap =
//  back, hold 0.8 s = next. APDS-9960 swipes (see common.h GESTURE_*) = next / back / play-pause.
// =============================================================================
constexpr int W = 160, H = 128;
const uint16_t C_PINK = rgb(255, 70, 160), C_PINK_L = rgb(255, 140, 205), C_LYRIC_PINK = rgb(255, 120, 200);
const uint16_t C_WHITE = rgb(255, 255, 255), C_CREAM = rgb(255, 250, 224), C_DIM = rgb(128, 116, 190);
const uint16_t C_TIME = rgb(160, 150, 215), C_TRACK = rgb(70, 56, 130);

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
static uint32_t flashUntil[3] = {0, 0, 0};          // button press feedback: 0 back, 1 play, 2 next
static uint16_t barCol[20];
static float    barH[25], barCap[25];

[[maybe_unused]] static uint32_t buzzOffAt = 0; static int lastStep = -1;

// ---------------------------------------------------------------- controls
static void flash(int b) { flashUntil[b] = millis() + 160; }
static void startTrack(int i) { trackIdx = (i + NTRACKS) % NTRACKS; songMs = 0; lastStep = -1; buzzTone(0); Serial.printf("track: %s\n", TRACKS[trackIdx].name); }
static void doNext()  { flash(2); playing = true; startTrack(trackIdx + 1); }
static void doBack()  { flash(0); if (songMs > 3000) startTrack(trackIdx); else startTrack(trackIdx - 1); }
static void doToggle() { flash(1); playing = !playing; if (!playing) buzzTone(0); Serial.println(playing ? "play" : "pause"); }

static void handleTouch(uint32_t now) {
  static bool down = false, holdDone = false, pending = false; static uint32_t downAt = 0, tapAt = 0;
  bool t = gTouch;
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
static void command(char c) {          // serial commands, forwarded by the main sketch
  if (c == 'n') doNext(); else if (c == 'p') doBack(); else if (c == ' ') doToggle();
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


static void gesture(uint8_t g) {
  if (g == GESTURE_NEXT) doNext(); else if (g == GESTURE_BACK) doBack();
  else if (g == GESTURE_PLAY_A || g == GESTURE_PLAY_B) doToggle();
}
static void init() {
  for (int i = 0; i < 20; i++) { float f = i / 19.0f; barCol[i] = rgb(lerp8(255, 90, f), lerp8(70, 236, f), lerp8(170, 255, f)); }
  for (int i = 0; i < 25; i++) { barH[i] = 2; barCap[i] = 3; }
  trackIdx = 0; songMs = 0; playing = true;
}
static void enter(uint32_t now) { (void)now; lastStep = -1; if (!playing) buzzTone(0); }
static void leave() { buzzTone(0); }

static void frame(uint32_t now, float dt) {
  static uint32_t lastBeat = 0xFFFFFFFF;
  handleTouch(now);
  if (playing) { songMs += dt * 1000.0f; if (songMs >= TRACKS[trackIdx].lenMs) startTrack(trackIdx + 1); }
  const Track& T = TRACKS[trackIdx];
  float beatMs = 60000.0f / T.bpm, beatPos = songMs / beatMs, ph = beatPos - floorf(beatPos);
  uint32_t beatNo = (uint32_t)beatPos;

#if USE_BUZZER
  if (!TOUCH_BEEP_ONLY && playing && !gMuted) {            // melody: one note per eighth, 60% gate so notes are separated
    int step = (int)(songMs / (beatMs / 2.0f));
    if (step != lastStep) { lastStep = step; int f = T.melody[step & 15]; if (f) { buzzTone(f); buzzOffAt = now + (uint32_t)(beatMs / 2.0f * 0.6f); } }
  }
  if (buzzOffAt && now >= buzzOffAt) { buzzTone(0); buzzOffAt = 0; }
#endif
  if (playing && beatNo != lastBeat) { lastBeat = beatNo; spawnNote(); }
  updateBars(beatPos, playing);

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
}
