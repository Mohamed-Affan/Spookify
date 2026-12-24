// =============================================================================
//  focus_mode.h - FOCUS mode (bot turned left, landscape): the orange digital clock.
//  Two panels = MM : SS. Default is a 25:00 focus COUNTDOWN; double tap switches to a STOPWATCH (counts up).
//  Touch: tap = start / pause     double tap = switch focus <-> stopwatch     hold 0.8 s = reset
//         (hold again while already reset = next preset 25 -> 15 -> 50 -> 5 minutes)
//  Labels: "go" lit while running, "zz" lit while paused / stopped. The dot blinks next to the lit one.
//  When the countdown ends the digits flash and the buzzer rings for 8 s, even if you left this mode
//  (tick() runs every loop); tap to stop. Serial: F30 = set the focus length to 30 minutes.
//  The clock background is focus_assets.h (tools/make_focus_screen.py --header); digits are drawn here.
// =============================================================================
constexpr int W = 160, H = 128;
const uint16_t DARK = rgb(54, 24, 14), BEV = rgb(96, 46, 24), LIT_LBL = rgb(255, 190, 100), DIM_LBL = rgb(120, 112, 165);

enum Kind : uint8_t { K_COUNT, K_WATCH };
static Kind     kind = K_COUNT;
static bool     running = false, done = false;
static uint32_t accMs = 0, startedAt = 0, alarmUntil = 0, nextAlarm = 0;
static uint8_t  totalMin = 25;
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
// bit0 a (top), 1 b (top right), 2 c (bottom right), 3 d (bottom), 4 e (bottom left), 5 f (top left), 6 g (middle)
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

// ---------------------------------------------------------------- timer logic
static char tbuf[16];
static void startPause(uint32_t now) {
  if (done) { reset(); startSeq(S_CHIRP); return; }
  if (running) { accMs += now - startedAt; running = false; }
  else { if (kind == K_COUNT && accMs >= totalMs()) accMs = 0; startedAt = now; running = true; }
  startSeq(S_CHIRP);
}
static void switchKind(uint32_t now) {
  kind = kind == K_COUNT ? K_WATCH : K_COUNT; reset();
  toast(kind == K_COUNT ? "focus timer" : "stopwatch", now); startSeq(S_HAPPY);
}
static void holdAction(uint32_t now) {
  if (!running && accMs == 0 && !done && kind == K_COUNT) {          // already reset: next preset
    int i = 0; for (int k = 0; k < (int)sizeof PRESETS; k++) if (PRESETS[k] == totalMin) i = k + 1;
    totalMin = PRESETS[i % sizeof PRESETS];
    snprintf(tbuf, sizeof tbuf, "%d min", totalMin); toast(tbuf, now);
  } else { reset(); toast("reset", now); }
  startSeq(S_WARN);
}
static void setMinutes(int m, uint32_t now) {
  if (m < 1 || m > 99) return;
  totalMin = m; kind = K_COUNT; reset(); snprintf(tbuf, sizeof tbuf, "%d min", totalMin); toast(tbuf, now); Serial.printf("focus length: %d min\n", m);
}
// runs every loop (even in other modes): detects the end of the countdown and rings the alarm
static void tick(uint32_t now) {
  if (running && kind == K_COUNT && elapsedMs(now) >= totalMs()) {
    running = false; accMs = totalMs(); done = true; alarmUntil = now + 8000; nextAlarm = now;
    toast("timer done!", now, 3000); Serial.println("focus: time's up");
  }
  if (done && (int32_t)(now - alarmUntil) < 0 && (int32_t)(now - nextAlarm) >= 0) { startSeq(S_ALARM); nextAlarm = now + 1300; }
}

// ---------------------------------------------------------------- touch (tap / double tap / hold)
static void handleTouch(uint32_t now) {
  static bool down = false, holdDone = false, pending = false; static uint32_t downAt = 0, tapAt = 0;
  bool t = gTouch;
  if (t && !down) { down = true; downAt = now; holdDone = false; }
  if (down && t && !holdDone && now - downAt >= 800) { holdDone = true; pending = false; holdAction(now); }
  if (!t && down) {
    down = false;
    if (!holdDone && now - downAt < 600) {
      if (pending && now - tapAt < 450) { pending = false; switchKind(now); }
      else { pending = true; tapAt = now; }
    }
  }
  if (pending && !down && now - tapAt >= 450) { pending = false; startPause(now); }
}

static void enter(uint32_t now) { (void)now; }
static void frame(uint32_t now, float dt) {
  (void)dt;
  handleTouch(now);
  fb.pushImage(0, 0, FOCUS_BG_W, FOCUS_BG_H, (uint16_t*)FOCUS_BG);

  uint32_t secs;
  if (kind == K_COUNT) { uint32_t el = elapsedMs(now), tot = totalMs(); secs = (el >= tot) ? 0 : (tot - el + 999) / 1000; }
  else secs = (elapsedMs(now) / 1000) % 6000;
  int mm = (secs / 60) % 100, ss = secs % 60;
  bool lit = !(done && ((now / 250) & 1));                       // flash when the timer is done
  digit(27, 26, mm / 10, lit);  digit(56, 26, mm % 10, lit);
  digit(93, 26, ss / 10, lit);  digit(122, 26, ss % 10, lit);

  bool goLit = running || (done && ((now / 250) & 1)), zzLit = !running && !done;
  drawText("go", 8, 22, goLit ? LIT_LBL : DIM_LBL, nullptr, false);
  drawText("zz", 8, 36, zzLit ? LIT_LBL : DIM_LBL, nullptr, false);
  bool dotOn = running ? ((now / 500) & 1) : true;
  if (dotOn && (goLit || zzLit)) {
    int dy = (goLit ? 22 : 36) + 3;
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) if (x * x + y * y <= 5) fb.drawPixel(30 + x, dy + y, DARK);
  }
  drawText(kind == K_COUNT ? "fo" : "sw", 8, 56, DIM_LBL, nullptr, false);
  if (kind == K_COUNT) { char p[4]; snprintf(p, sizeof p, "%d", totalMin); drawText(p, 8, 68, DIM_LBL, nullptr, false); }
}
