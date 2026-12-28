// =============================================================================
//  buddy_mode.h - BUDDY mode (bot right-side-down, portrait design). Big Mimikyu on the live time-of-day scenery
//  (reuses the home screen's sky / sea / grass) that talks to you with speech bubbles.
//
//  What it reacts to                         what it does / says
//    tap                                     happy hop + hearts ("that tickles!"); many quick taps -> "so many pokes!!"
//    hold (> 0.6 s)                          purring while petted, hearts ("mmm, don't stop")
//    shake (MPU6050)                         dizzy wobble, stars circle its head ("whoaaa! dizzy!!")
//    hot room (DHT11 >= 32 C, clears <= 30)  sweats and complains; says so when it cools down
//    face-down (MPU6050)                     goes to sleep ("it's dark... night night"), wakes when you lift it
//    nothing for 45 s / 90 s                 sleepy -> asleep (zzz); any touch / shake wakes it
//    idle                                    chats every ~14-24 s (depends on time of day, humidity)
//  The sprite is the user's own art, only moved / squashed / flipped (77x96, buddy_assets.h).
// =============================================================================
constexpr int W = 128, H = 160;
constexpr int FEET_Y = 150, CX = 64;
const uint16_t INK = rgb(14, 27, 57), PAPER = rgb(255, 250, 224);

enum St : uint8_t { ST_IDLE, ST_HAPPY, ST_PURR, ST_DIZZY, ST_HOT, ST_SLEEPY, ST_SLEEP, ST_WAKE };
static St       st = ST_IDLE;
static uint32_t stSince = 0, lastInput = 0, nextChat = 0, bubbleStart = 0, bubbleUntil = 0, nextPurr = 0, nextFx = 0, tapWindow = 0;
static uint8_t  tapCount = 0;
static bool     petting = false, tdown = false, swallow = false, hotLatch = false, faceDownPrev = false, lookFlip = false;
static uint32_t tAt = 0, nextLook = 0;
static char     bubble[56] = "";

// ---------------------------------------------------------------- the things it says (<= 3 lines of 17 characters)
static const char* const GREET[]  = {"hello again!", "oh! you flipped me!", "hi hi hi! hello!", "i was waiting for you", "surprise! it's me!"};
static const char* const TAP[]    = {"hehe!", "that tickles!", "boop!", "again again!", "hey! no poking", "poke poke poke", "i'm cute, right?", "ooh, do it again"};
static const char* const SPAM[]   = {"okay okay i get it!", "so many pokes!!", "stop, i'm dizzy!", "you love poking me"};
static const char* const PET[]    = {"purrrr...", "that feels nice", "mmm, don't stop", "so cozy...", "best pets ever"};
static const char* const PET_END[]= {"aww, more later?", "that was nice!", "thank you!"};
static const char* const SHAKE[]  = {"whoaaa! dizzy!!", "too fast!! help!", "the room is spinning", "so many stars!", "earthquake?!"};
static const char* const AFTER_DIZZY[] = {"uhh... what happened", "i need a moment", "my head is spinning"};
static const char* const HOT[]    = {"it's so hot!!", "i'm melting...", "fan please...", "too warm for a ghost", "phew... sweaty"};
static const char* const COOL[]   = {"ahh, much better!", "finally cooler!"};
static const char* const SLEEPY[] = {"so sleepy...", "yawn... bedtime?", "my eyes are heavy"};
static const char* const WAKE[]   = {"huh?! i'm up!", "five more minutes...", "oh! hello!"};
static const char* const BACK[]   = {"oh, there you are!", "hi! did you miss me?"};
static const char* const HUMID_HI[] = {"so humid today...", "my cloth feels damp"};
static const char* const HUMID_LO[] = {"the air is so dry", "i need some water"};
static const char* const MORN[]   = {"good morning!", "yawn... so early", "is it breakfast yet?"};
static const char* const NOON[]   = {"what shall we do?", "i'm feeling okay", "got any snacks?"};
static const char* const EVE[]    = {"nice evening, right?", "the sky is so pretty", "dinner time soon!"};
static const char* const NIGHT[]  = {"let's play!!", "i love the night!", "wanna hear a secret?"};
static const char* const LATE[]   = {"shouldn't you sleep?", "it's so late...", "go to bed, human!"};

template <size_t N> static const char* pick(const char* const (&a)[N]) {
  static const char* last = nullptr; const char* r = a[random(N)];
  for (int t = 0; t < 6 && r == last && N > 1; t++) r = a[random(N)];
  last = r; return r;
}
static void say(const char* s, uint32_t now, uint32_t ms = 3800) { strncpy(bubble, s, sizeof bubble - 1); bubble[sizeof bubble - 1] = 0; bubbleStart = now; bubbleUntil = now + ms; }
static void setState(St s, uint32_t now) { st = s; stSince = now; }

// ---------------------------------------------------------------- particles: heart / zzz / drop
struct Part { bool on; uint8_t type; float x, y, vx, vy; uint16_t age, life; };   // 0 heart, 1 zzz, 2 sweat drop, 3 spark
static Part parts[16];
static void spawn(uint8_t type, float x, float y, float vx, float vy, uint16_t life) { for (auto& p : parts) if (!p.on) { p = {true, type, x, y, vx, vy, 0, life}; return; } }
static const uint8_t DROPBM[5] = {0b00100, 0b00100, 0b01110, 0b01110, 0b00100};
static void partsUpdate(float dt) {
  for (auto& p : parts) if (p.on) {
    p.age += (uint16_t)(dt * 1000); if (p.age >= p.life) { p.on = false; continue; }
    p.x += p.vx * dt; p.y += p.vy * dt; if (p.type == 1 || p.type == 0) p.x += sinf(p.age / 200.0f) * 0.4f;
  }
}
static void partsDraw(uint32_t now) {
  for (auto& p : parts) if (p.on) {
    int x = (int)p.x, y = (int)p.y;
    if (p.type == 0)      home::drawMask(home::HEART, 5, 5, x, y, 2, rgb(255, 90, 120), home::NAVY);
    else if (p.type == 1) home::drawMask(home::ZZZ, 3, 5, x, y, 2, home::CREAM, home::NAVY);
    else if (p.type == 2) home::drawMask(DROPBM, 5, 5, x, y, 2, rgb(110, 190, 255), home::NAVY);
    else if ((now / 90 + p.age) & 1) home::drawMask(home::SPARK, 3, 3, x, y, 2, rgb(255, 232, 120), -1);
  }
}

// ---------------------------------------------------------------- events
static void wakeUp(uint32_t now, const char* line) { setState(ST_WAKE, now); say(line, now); startSeq(S_CHIRP); lastInput = now; }
static void onTap(uint32_t now) {
  lastInput = now;
  if (st == ST_SLEEP || st == ST_SLEEPY) { wakeUp(now, pick(WAKE)); return; }
  if (now - tapWindow > 4000) { tapWindow = now; tapCount = 0; }
  tapCount++;
  setState(ST_HAPPY, now);
  say(tapCount >= 6 ? pick(SPAM) : pick(TAP), now);
  if (tapCount >= 6) tapCount = 0;
  startSeq(S_HAPPY);
  for (int i = 0; i < 3; i++) spawn(0, CX - 18 + i * 16 + random(-4, 5), FEET_Y - BUDDY_H - 6 - random(0, 8), random(-8, 9), -26 - random(0, 10), 900);
}
static void petBegin(uint32_t now) {
  petting = true; lastInput = now;
  if (st == ST_SLEEP || st == ST_SLEEPY) { wakeUp(now, pick(WAKE)); return; }
  setState(ST_PURR, now); say(pick(PET), now, 4500); nextPurr = now; nextFx = now;
}
static void petEnd(uint32_t now) { petting = false; if (st == ST_PURR) { setState(ST_IDLE, now); say(pick(PET_END), now); } lastInput = now; }
static void onShake(uint32_t now) {
  lastInput = now; petting = false;
  setState(ST_DIZZY, now); say(pick(SHAKE), now, 3000); startSeq(S_RATTLE);
}

// ---------------------------------------------------------------- bubble (word-wrapped, typewriter effect)
constexpr int MAXC = 17;
static int wrap(const char* s, char L[3][20]) {
  int n = 0, cur = 0; L[0][0] = 0; const char* p = s;
  while (*p && n < 3) {
    while (*p == ' ') p++;
    const char* e = p; while (*e && *e != ' ') e++;
    int wl = e - p; if (!wl) break;
    if (cur > 0 && cur + 1 + wl > MAXC) { n++; if (n >= 3) break; cur = 0; L[n][0] = 0; }
    if (cur > 0) L[n][cur++] = ' ';
    for (int i = 0; i < wl && cur < MAXC; i++) L[n][cur++] = p[i];
    L[n][cur] = 0; p = e;
  }
  return L[n][0] ? n + 1 : n;
}
static void drawBubble(uint32_t now) {
  if (!bubble[0] || (int32_t)(now - bubbleUntil) >= 0) return;
  char L[3][20]; int nl = wrap(bubble, L); if (nl == 0) return;
  int h = nl * 9 + 8, x0 = 8, y0 = 6, w = 112;
  fb.fillRect(x0 + 1, y0, w - 2, h, INK); fb.fillRect(x0, y0 + 1, w, h - 2, INK);               // outline (rounded corners)
  fb.fillRect(x0 + 2, y0 + 1, w - 4, h - 2, PAPER); fb.fillRect(x0 + 1, y0 + 2, w - 2, h - 4, PAPER);
  for (int r = 0; r < 7; r++) {                                                                     // tail pointing down at the head
    int half = 6 - r; fb.fillRect(CX - 8 - half, y0 + h + r, half * 2 + 1, 1, INK);
    if (half > 1) fb.fillRect(CX - 8 - half + 1, y0 + h + r, half * 2 - 1, 1, PAPER);
  }
  fb.fillRect(CX - 14, y0 + h - 1, 13, 2, PAPER);
  int shown = (int)((now - bubbleStart) / 32) + 1;
  for (int i = 0; i < nl; i++) {
    char tmp[20]; int len = strlen(L[i]), k = shown < len ? shown : len; if (k <= 0) break;
    memcpy(tmp, L[i], k); tmp[k] = 0; drawText(tmp, x0 + 6, y0 + 5 + i * 9, INK, nullptr, false);
    shown -= len + 1; if (shown <= 0) break;
  }
}

// ---------------------------------------------------------------- mascot
static uint16_t col[BUDDY_NCOL + 1];
static void updateColors(bool dim) {
  uint8_t mt[3] = {(uint8_t)((510 + home::look.tint[0]) / 3), (uint8_t)((510 + home::look.tint[1]) / 3), (uint8_t)((510 + home::look.tint[2]) / 3)};   // a third of the scene tint
  for (int n = 0; n < BUDDY_NCOL; n++) {
    uint8_t c[3] = {pgm_read_byte(BUDDY_PAL + n * 3), pgm_read_byte(BUDDY_PAL + n * 3 + 1), pgm_read_byte(BUDDY_PAL + n * 3 + 2)};
    uint16_t v = home::tinted(c, mt); col[n + 1] = dim ? home::darken(v) : v;
  }
}
static void drawBuddy(int cx, int bottom, int dw, int dh, bool flip) {
  int x0 = cx - dw / 2, y0 = bottom - dh;
  for (int dy = 0; dy < dh; dy++) {
    int sy = dy * BUDDY_H / dh;
    for (int dx = 0; dx < dw; dx++) {
      int sx = dx * BUDDY_W / dw; if (flip) sx = BUDDY_W - 1 - sx;
      uint8_t ix = pgm_read_byte(BUDDY_IDX + sy * BUDDY_W + sx);
      if (ix) fb.drawPixel(x0 + dx, y0 + dy, col[ix]);
    }
  }
}

static uint32_t lastLook = 0xFFFFFFFF;
static void enter(uint32_t now) {
  setState(ST_IDLE, now); lastInput = now; petting = false; tdown = gTouch; swallow = gTouch; tapCount = 0;
  nextChat = now + random(14000, 24000); lastLook = 0xFFFFFFFF; faceDownPrev = false;
  for (auto& p : parts) p.on = false;
  say(pick(GREET), now, 4200);
}
static void leave() { petting = false; }

static void frame(uint32_t now, float dt) {
  // ---- input
  bool t = gTouch;
  if (swallow) { if (!t) swallow = false; t = false; tdown = false; }          // ignore a press that started in the previous mode
  if (t && !tdown) { tdown = true; tAt = now; lastInput = now; }
  if (tdown && t && !petting && now - tAt > 600) petBegin(now);
  if (!t && tdown) { tdown = false; if (petting) petEnd(now); else onTap(now); }
  if (gShake) { gShake = false; onShake(now); }

  // ---- sensors -> moods
  if (!isnan(gTempC)) {
    if (!hotLatch && gTempC >= 32.0f) { hotLatch = true; if (st != ST_DIZZY && st != ST_SLEEP) { setState(ST_HOT, now); say(pick(HOT), now, 4500); startSeq(S_WARN); } }
    else if (hotLatch && gTempC <= 30.0f) { hotLatch = false; if (st == ST_HOT) { setState(ST_IDLE, now); say(pick(COOL), now); } }
  }
  if (gFaceDown && !faceDownPrev) { setState(ST_SLEEP, now); say("it's dark... night night", now, 5000); startSeq(S_LULLABY); }
  if (!gFaceDown && faceDownPrev) wakeUp(now, pick(BACK));
  faceDownPrev = gFaceDown;

  // ---- timers
  if (st == ST_HAPPY && now - stSince > 700) setState(ST_IDLE, now);
  if (st == ST_WAKE  && now - stSince > 900) setState(ST_IDLE, now);
  if (st == ST_DIZZY && now - stSince > 2600) { setState(ST_IDLE, now); say(pick(AFTER_DIZZY), now); }
  if (st == ST_HOT && !hotLatch) setState(ST_IDLE, now);
  if (st == ST_IDLE && now - lastInput > 45000) { setState(ST_SLEEPY, now); say(pick(SLEEPY), now, 4000); }
  if (st == ST_SLEEPY && now - lastInput > 90000) { setState(ST_SLEEP, now); say("zzz...", now, 3000); }
  if (st == ST_IDLE && (int32_t)(now - nextChat) >= 0 && (int32_t)(now - bubbleUntil) >= 0) {
    nextChat = now + random(14000, 24000);
    int hr = home::secOfDay() / 3600;
    if (!isnan(gHumi) && gHumi >= 75 && random(100) < 30) say(pick(HUMID_HI), now);
    else if (!isnan(gHumi) && gHumi <= 30 && random(100) < 30) say(pick(HUMID_LO), now);
    else say(hr < 5 ? pick(LATE) : hr < 12 ? pick(MORN) : hr < 17 ? pick(NOON) : hr < 20 ? pick(EVE) : pick(NIGHT), now);
  }
  if (now >= nextLook) { nextLook = now + random(4000, 9000); if (st == ST_IDLE) lookFlip = !lookFlip; }   // glances the other way now and then

  // ---- effects
  if (st == ST_PURR) {
    if (!seq && now >= nextPurr) { startSeq(S_PURR); nextPurr = now + 900; }
    if (now >= nextFx) { nextFx = now + 600; spawn(0, CX - 6 + random(-14, 15), FEET_Y - BUDDY_H - 4, random(-6, 7), -24, 1000); }
  }
  if (st == ST_HOT && now >= nextFx) { nextFx = now + 380; spawn(2, CX + 18 + random(0, 14), FEET_Y - BUDDY_H + 14, 4, 26, 700); }
  if ((st == ST_SLEEP || st == ST_SLEEPY) && now >= nextFx) { nextFx = now + 1700; spawn(1, CX + 22, FEET_Y - BUDDY_H + 6, 5, -9, 2000); }
  partsUpdate(dt);

  // ---- scene (the home screen's live sky / sea / grass)
  if (now - lastLook >= 500 || lastLook == 0xFFFFFFFF) { lastLook = now; home::updateLook(home::secOfDay() / 3600.0f); }
  float hour = home::secOfDay() / 3600.0f;
  for (auto& c : home::clouds) { c.x += c.v * dt; if (c.x > W) c.x = -c.w; }
  home::drawSky(); home::drawStars(now); home::drawSunMoon(hour); home::drawClouds(); home::drawLand(now);

  // ---- pose
  int lift = 0, sway = 0, squash = 0; float u;
  switch (st) {
    case ST_IDLE:   squash = sinf(now * 6.2832f / 2400.0f) > 0.4f ? 1 : 0; break;
    case ST_HAPPY:  u = (now - stSince) / 700.0f; if (u > 1) u = 1; lift = (int)(26 * 4 * u * (1 - u)); squash = (u < 0.12f || u > 0.88f) ? 4 : 0; break;
    case ST_WAKE:   u = (now - stSince) / 900.0f; if (u > 1) u = 1; lift = (int)(34 * 4 * u * (1 - u)); sway = (int)(3 * sinf(now * 0.03f)); break;
    case ST_PURR:   squash = 2 + (int)(2 * sinf(now * 6.2832f / 700.0f)); break;
    case ST_DIZZY:  sway = (int)(7 * sinf(now * 0.02f)); break;
    case ST_HOT:    sway = ((now / 70) & 1) ? 1 : -1; squash = sinf(now / 300.0f) > 0 ? 1 : 0; break;
    case ST_SLEEPY: squash = sinf(now * 6.2832f / 3000.0f) > 0.2f ? 3 : 1; break;
    case ST_SLEEP:  squash = 4 + (sinf(now * 6.2832f / 3600.0f) > 0.4f ? 1 : 0); break;
  }
  updateColors(st == ST_SLEEP);
  int dw = BUDDY_W + squash, dh = BUDDY_H - squash;
  int rx = 24 - lift / 3;                                                       // soft shadow on the grass
  for (int dy = -3; dy <= 3; dy++) for (int dx = -rx; dx <= rx; dx++)
    if ((dx * dx) * 9 + (dy * dy) * rx * rx <= rx * rx * 9) { int px = CX + dx, py = FEET_Y - 1 + dy; fb.drawPixel(px, py, home::darken(fb.readPixel(px, py))); }
  drawBuddy(CX + sway, FEET_Y - lift, dw, dh, lookFlip);
  if (st == ST_DIZZY) for (int k = 0; k < 3; k++) {                             // stars circling the head
    float a = now * 0.006f + k * 2.094f;
    int sx = CX + (int)(cosf(a) * 26), sy = FEET_Y - BUDDY_H + 10 + (int)(sinf(a) * 7);
    home::drawMask(home::SPARK, 3, 3, sx, sy, 2, rgb(255, 232, 120), home::NAVY);
  }
  partsDraw(now);
  drawBubble(now);
}
