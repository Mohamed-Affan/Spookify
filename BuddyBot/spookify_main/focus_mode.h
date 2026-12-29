// =============================================================================
//  focus_mode.h - FOCUS mode (bot upside-down, landscape): the orange digital countdown.
//  Two panels = MM : SS. Touch edits four digits before starting a custom countdown.
//  Touch: single tap = increment digit; double tap = next digit; hold 0.8 s = start / edit.
//  Labels: "go" lit while running, "zz" lit while paused / stopped. The dot blinks next to the lit one.
//  When countdown ends, digits flash and buzzer rings for 8 s (tick() runs every loop).
// =============================================================================
constexpr int W = 160, H = 128;
const uint16_t DARK = rgb(54, 24, 14), BEV = rgb(96, 46, 24), LIT_LBL = rgb(255, 190, 100), DIM_LBL = rgb(120, 112, 165);

enum Kind : uint8_t { K_COUNT, K_WATCH };
static Kind kind = K_COUNT;
static bool running = false, done = false;
static uint32_t accMs = 0, startedAt = 0, alarmUntil = 0, nextAlarm = 0;
static uint8_t totalMin = 25;
static const uint8_t PRESETS[] = {25, 15, 50, 5};

static uint32_t totalMs() { return totalMin * 60000UL; }
static uint32_t elapsedMs(uint32_t now) { return accMs + (running ? now - startedAt : 0); }
static void reset() { running = false; done = false; accMs = 0; alarmUntil = 0; }

// ---------------------------------------------------------------- 7-segment digits with pointed (hexagon) segments
static uint16_t shade(uint16_t c, int k) { int r = ((c >> 11) & 31) * k / 256, g = ((c >> 5) & 63) * k / 256, b = (c & 31) * k / 256; return (r << 11) | (g << 5) | b; }
static void hseg(int x, int y, int L, int t, bool ghost) {
  for (int r = 0; r < t; r++) {
    int trim = (t - 1) / 2 - min(r, t - 1 - r);
    for (int xx = x + trim; xx < x + L - trim; xx++) fb.drawPixel(xx, y + r, ghost ? shade(fb.readPixel(xx, y + r), 226) : (r ? DARK : BEV));
  }
}
static void vseg(int x, int y, int L, int t, bool ghost) {
  for (int c = 0; c < t; c++) {
    int trim = (t - 1) / 2 - min(c, t - 1 - c);
    for (int yy = y + trim; yy < y + L - trim; yy++) fb.drawPixel(x + c, yy, ghost ? shade(fb.readPixel(x + c, yy), 226) : DARK);
  }
}
static const uint8_t SEGMASK[10] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
static void digit(int dx, int dy, int v, bool lit) {
  const int w = 24, h = 76, t = 7, yc = dy + h / 2, Lh = w - 2, Lv = h / 2 - 1;
  uint8_t m = lit ? SEGMASK[v] : 0;
  hseg(dx + 1, dy, Lh, t, !(m & 1));
  vseg(dx + w - t, dy + 1, Lv, t, !(m & 2));
  vseg(dx + w - t, yc, Lv, t, !(m & 4));
  hseg(dx + 1, dy + h - t, Lh, t, !(m & 8));
  vseg(dx, yc, Lv, t, !(m & 16));
  vseg(dx, dy + 1, Lv, t, !(m & 32));
  hseg(dx + 1, yc - t / 2, Lh, t, !(m & 64));
}

// ---------------------------------------------------------------- custom focus timer
static char tbuf[16];
static bool editing = true;
static uint8_t editDigits[4] = {0, 0, 0, 0};
static uint8_t selectedDigit = 0;
static uint32_t configuredSeconds = 0;

static void resetTimer() { running = false; done = false; accMs = 0; alarmUntil = 0; }
static void digitsFromSeconds(uint32_t value) {
  uint32_t mm = (value / 60) % 100, ss = value % 60;
  editDigits[0] = mm / 10; editDigits[1] = mm % 10;
  editDigits[2] = ss / 10; editDigits[3] = ss % 10;
}
static uint32_t secondsFromDigits() {
  uint32_t mm = editDigits[0] * 10 + editDigits[1];
  uint32_t ss = editDigits[2] * 10 + editDigits[3];
  if (ss > 59) ss = 59;
  return mm * 60 + ss;
}
static void beginEditing(uint32_t now) {
  configuredSeconds = secondsFromDigits();
  resetTimer(); editing = true; selectedDigit = 0;
  toast("set focus time", now); startSeq(S_WARN);
}
static void startCountdown(uint32_t now) {
  configuredSeconds = secondsFromDigits();
  if (configuredSeconds == 0) { toast("set time first", now); startSeq(S_WARN); return; }
  resetTimer(); editing = false; startedAt = now; running = true;
  toast("focus started", now); startSeq(S_HAPPY);
}
static void tick(uint32_t now) {
  if (running && elapsedMs(now) >= configuredSeconds * 1000UL) {
    running = false; accMs = configuredSeconds * 1000UL; done = true;
    alarmUntil = now + 8000; nextAlarm = now;
    toast("timer done!", now, 3000); Serial.println("focus: time's up");
  }
  if (done && (int32_t)(now - alarmUntil) < 0 && (int32_t)(now - nextAlarm) >= 0) {
    startSeq(S_ALARM); nextAlarm = now + 1300;
  }
}
static void singleTap(uint32_t now) {
  if (!editing) return;
  uint8_t maxValue = (selectedDigit == 2) ? 5 : 9;
  editDigits[selectedDigit] = (editDigits[selectedDigit] + 1) % (maxValue + 1);
  configuredSeconds = secondsFromDigits();
  startSeq(S_CHIRP);
}
static void doubleTap(uint32_t now) {
  if (editing) { selectedDigit = (selectedDigit + 1) % 4; startSeq(S_CHIRP); }
}
static void holdAction(uint32_t now) {
  if (editing) startCountdown(now);
  else beginEditing(now);
}
static void setMinutes(int m, uint32_t now) {
  if (m < 0 || m > 99) return;
  configuredSeconds = (uint32_t)m * 60;
  digitsFromSeconds(configuredSeconds);
  resetTimer(); editing = true; selectedDigit = 0;
  snprintf(tbuf, sizeof tbuf, "%d min", m); toast(tbuf, now);
  Serial.printf("focus length: %d min\n", m);
}

// ---------------------------------------------------------------- touch: single tap edits digit, double tap selects next digit, hold starts/edits
static void handleTouch(uint32_t now) {
  static bool down = false, holdDone = false, pending = false;
  static uint32_t downAt = 0, tapAt = 0;
  bool t = gTouch;
  if (t && !down) { down = true; downAt = now; holdDone = false; }
  if (down && t && !holdDone && now - downAt >= 800) {
    holdDone = true; pending = false; holdAction(now);
  }
  if (!t && down) {
    down = false;
    if (!holdDone && now - downAt < 600) {
      if (pending && now - tapAt < 450) { pending = false; doubleTap(now); }
      else { if (pending) singleTap(now); pending = true; tapAt = now; }
    }
  }
  if (pending && !down && now - tapAt >= 450) { pending = false; singleTap(now); }
}

static void enter(uint32_t now) {
  (void)now;
  if (running || done) return;          // keep a running / finished timer when coming back to this mode
  digitsFromSeconds(configuredSeconds);
  resetTimer(); editing = true; selectedDigit = 0;
}
static void frame(uint32_t now, float dt) {
  (void)dt;
  handleTouch(now);
  fb.pushImage(0, 0, FOCUS_BG_W, FOCUS_BG_H, (uint16_t*)FOCUS_BG);
  bool lit = !(done && ((now / 250) & 1));
  if (editing) {
    digit(27, 26, editDigits[0], lit); digit(56, 26, editDigits[1], lit);
    digit(93, 26, editDigits[2], lit); digit(122, 26, editDigits[3], lit);
  } else {
    uint32_t total = configuredSeconds * 1000UL, el = elapsedMs(now);
    uint32_t secs = (el >= total) ? 0 : (total - el + 999) / 1000;
    int mm = (secs / 60) % 100, ss = secs % 60;
    digit(27, 26, mm / 10, lit); digit(56, 26, mm % 10, lit);
    digit(93, 26, ss / 10, lit); digit(122, 26, ss % 10, lit);
  }
  if (editing) {
    const int dx[4] = {27, 56, 93, 122};
    for (int x = dx[selectedDigit]; x < dx[selectedDigit] + 24; x++) fb.drawPixel(x, 106, LIT_LBL);
    fb.drawPixel(dx[selectedDigit] + 11, 108, LIT_LBL);
  }
  bool goLit = running || (done && ((now / 250) & 1));
  bool zzLit = !running && !done;
  drawText("go", 8, 22, goLit ? LIT_LBL : DIM_LBL, nullptr, false);
  drawText("zz", 8, 36, zzLit ? LIT_LBL : DIM_LBL, nullptr, false);
  bool dotOn = running ? ((now / 500) & 1) : true;
  if (dotOn && (goLit || zzLit)) {
    int dy = (goLit ? 22 : 36) + 3;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++)
      if (x * x + y * y <= 5) fb.drawPixel(30 + x, dy + y, DARK);
  }
  drawText("fo", 8, 56, DIM_LBL, nullptr, false);
  if (editing) drawText("set", 8, 68, LIT_LBL, nullptr, false);
  else drawText("min", 8, 68, DIM_LBL, nullptr, false);
}
