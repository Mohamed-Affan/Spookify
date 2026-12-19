// SpriteAnimator.h - non-blocking Mimikyu desk-buddy animator for ESP32 + TFT_eSPI.
//
// RAM: ONE 16-bit TFT_eSprite canvas (default 128x128 = 32,768 bytes) is the only
// allocation. Sprites stay in flash (PROGMEM) and are scaled by nearest-neighbour
// straight into the canvas, so no second buffer is needed. A full-screen sprite
// (e.g. 240x320 = 153,600 B) would NOT fit in a contiguous heap block on a
// PSRAM-less ESP32 - that is why only the mascot region is buffered.
//
// Usage: call update(millis()) every loop(); it never blocks and returns true
// when it drew a frame. Feed hardware events through the on*/set* methods.
#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <math.h>
#include "mimikyu_sprites.h"

#ifndef MIMI_CANVAS_W
#define MIMI_CANVAS_W 128      // 128 = full width of a 128x160 ST7735; must be >= sprite*scale + shake room
#endif
#ifndef MIMI_CANVAS_H
#define MIMI_CANVAS_H 128
#endif
#ifndef MIMI_SCALE
#define MIMI_SCALE (96 / MIMI_SPRITE_SIZE)   // integer scale -> 96x96 on screen (48px: 2x, 32px: 3x)
#endif
#ifndef MIMI_MINI_SCALE
#define MIMI_MINI_SCALE 1      // scale for the 32x32 "mini" (Spotify) sprite
#endif
#ifndef MIMI_GLYPH_SCALE
#define MIMI_GLYPH_SCALE 2     // pixel size of particle glyphs
#endif
#ifndef MIMI_FRAME_MS
#define MIMI_FRAME_MS 33       // ~30 fps
#endif
#ifndef MIMI_BASELINE_PAD
#define MIMI_BASELINE_PAD 12   // gap between the sprite's feet and canvas bottom
#endif
#ifndef MIMI_BG
#define MIMI_BG 0x0000         // canvas background (RGB565)
#endif
// The 16-bit TFT_eSprite buffer stores each pixel byte-swapped. If colours look
// wrong (red<->blue garble) set to 0. Set MIMI_USE_FILLRECT 1 to bypass direct
// buffer access entirely (slower, library-version independent).
#ifndef MIMI_SWAP_BYTES
#define MIMI_SWAP_BYTES 1
#endif
#ifndef MIMI_USE_FILLRECT
#define MIMI_USE_FILLRECT 0
#endif

constexpr uint16_t mimiRGB(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

namespace mimi_detail {
// 1-bit glyphs, MSB = leftmost pixel
static const uint8_t kHeart[] PROGMEM = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};        // 7x6
static const uint8_t kNote[]  PROGMEM = {0x07, 0x05, 0x04, 0x04, 0x0C, 0x1C, 0x0C};  // 5x7
static const uint8_t kZed[]   PROGMEM = {0x1F, 0x02, 0x04, 0x08, 0x1F};              // 5x5
static const uint8_t kDrop[]  PROGMEM = {0x02, 0x07, 0x07, 0x07, 0x02};              // 3x5
struct Glyph { const uint8_t* rows; uint8_t w, h; uint16_t color; };
static const Glyph kGlyphs[] = {
  {nullptr, 0, 0, 0},
  {kHeart, 7, 6, mimiRGB(255, 105, 150)},
  {kNote,  5, 7, mimiRGB(200, 170, 255)},
  {kZed,   5, 5, mimiRGB(220, 225, 255)},
  {kDrop,  3, 5, mimiRGB(90, 170, 255)},
};
}  // namespace mimi_detail

class SpriteAnimator {
 public:
  enum class Mood : uint8_t { Idle, Happy, Purr, Dizzy, Hot, Alarm, Sleep, Vibe };
  enum class Sound : uint8_t { None, ChirpUp, Purr, RattleDown, WarnBeep, Alarm, Lullaby };
  using SoundCb = void (*)(Sound);

  explicit SpriteAnimator(TFT_eSPI& tft) : tft_(tft), canvas_(&tft) {}

  // x,y = top-left of the mascot area on the screen. Returns false if the
  // canvas could not be allocated (check ESP.getMaxAllocHeap()).
  bool begin(int16_t x, int16_t y) {
    canvas_.setColorDepth(16);
    if (!canvas_.createSprite(MIMI_CANVAS_W, MIMI_CANVAS_H)) return false;
    x_ = x; y_ = y;
    canvas_.fillSprite(MIMI_BG);
    nextBlink_ = millis() + 2500;
    return true;
  }

  void setSoundCallback(SoundCb cb) { soundCb_ = cb; }

  // ---- hardware events -------------------------------------------------
  void onTap(uint32_t now = millis()) {            // TTP223 short touch
    tapStart_ = now; tapUntil_ = now + 1500; tapOn_ = true;
    if (mood_ == Mood::Happy) { sound(Sound::ChirpUp); spawnHeart(); }  // re-tap restarts bounce
  }
  void onShake(uint32_t now = millis()) {          // MPU-6050 shake / bump
    dizzyUntil_ = now + 2500; dizzyOn_ = true;
  }
  void setPetting(bool held)      { held_ = held; }     // TTP223 long press
  void setOverheated(bool hot)    { hot_ = hot; }       // DHT11 limit exceeded
  void setAlarm(bool on)          { alarm_ = on; }
  void setFaceDown(bool down)     { faceDown_ = down; } // MPU-6050 orientation
  void setVibing(bool playing)    { vibing_ = playing; }

  Mood mood() const { return mood_; }

  // ---- main tick -------------------------------------------------------
  bool update(uint32_t now) {
    if (now - lastFrame_ < MIMI_FRAME_MS) return false;
    uint32_t dtms = now - lastFrame_;
    if (dtms > 100) dtms = 100;
    lastFrame_ = now;
    ++frameNo_;

    resolveMood(now);
    if (mood_ == Mood::Alarm && now - lastAlarmSnd_ >= 1500) {
      lastAlarmSnd_ = now; sound(Sound::Alarm);
    }
    Pose p = compose(now);
    emit(now);
    stepParticles(dtms);

    canvas_.fillSprite(MIMI_BG);
    if (mood_ == Mood::Alarm && ((now / 200) & 1)) {      // flashing coral border
      for (int i = 0; i < 3; ++i)
        canvas_.drawRect(i, i, MIMI_CANVAS_W - 2 * i, MIMI_CANVAS_H - 2 * i, kCoral);
    }
    blit(*p.asset, rx_, ry_, p.scale, p.tint, p.tintAmt);
    drawParticles();
    canvas_.pushSprite(x_, y_);
    return true;
  }

 private:
  // ---- types ------------------------------------------------------------
  enum class PType : uint8_t { None, Heart, Note, Zed, Drop };
  struct Particle {
    PType type = PType::None;
    float x = 0, y = 0, vx = 0, vy = 0, phase = 0;
    uint16_t age = 0, life = 0;
  };
  struct Pose { const MimiAsset* asset; uint8_t scale; uint16_t tint; uint8_t tintAmt; };

  static constexpr uint8_t kMaxParticles = 8;
  static constexpr uint16_t kCoral  = mimiRGB(255, 127, 80);   // alarm border
  static constexpr uint16_t kPurple = mimiRGB(0x7A, 0x56, 0xB8);
  static constexpr uint16_t kWarm   = mimiRGB(255, 120, 80);

  static bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

  const MimiAsset* pick(MimiId id, MimiId fallback = MIMI_DISGUISED) const {
    const MimiAsset& a = MIMI_ASSETS[id];
    return a.data ? &a : &MIMI_ASSETS[fallback];
  }

  void sound(Sound s) { if (soundCb_ && s != Sound::None) soundCb_(s); }

  // ---- mood resolution (priority order) ----------------------------------
  void resolveMood(uint32_t now) {
    if (dizzyOn_ && reached(now, dizzyUntil_)) dizzyOn_ = false;
    if (tapOn_ && reached(now, tapUntil_)) tapOn_ = false;

    Mood m = Mood::Idle;
    if (alarm_)         m = Mood::Alarm;
    else if (faceDown_) m = Mood::Sleep;
    else if (dizzyOn_)  m = Mood::Dizzy;
    else if (tapOn_)    m = Mood::Happy;
    else if (held_)     m = Mood::Purr;
    else if (hot_)      m = Mood::Hot;
    else if (vibing_)   m = Mood::Vibe;

    if (m != mood_) {
      mood_ = m; moodSince_ = now; nextEmit_ = now;
      for (auto& q : pool_) q.type = PType::None;         // drop the old mood's particles
      switch (m) {
        case Mood::Happy: sound(Sound::ChirpUp); break;
        case Mood::Purr:  sound(Sound::Purr); break;
        case Mood::Dizzy: sound(Sound::RattleDown); break;
        case Mood::Hot:   sound(Sound::WarnBeep); break;
        case Mood::Alarm: sound(Sound::Alarm); lastAlarmSnd_ = now; break;
        case Mood::Sleep: sound(Sound::Lullaby); break;
        default: break;
      }
    }
  }

  static int sineStep(uint32_t now, uint32_t periodMs, float amp) {
    return (int)lroundf(amp * sinf(6.2831853f * (float)(now % periodMs) / (float)periodMs));
  }

  // ---- procedural motion --------------------------------------------------
  Pose compose(uint32_t now) {
    Pose p{pick(MIMI_DISGUISED), (uint8_t)MIMI_SCALE, 0, 0};
    int dx = 0, dy = 0;

    switch (mood_) {
      case Mood::Idle: {
        dy = sineStep(now, 800, 2);                       // breathing bob +-2px
        if (blinkOn_ && reached(now, blinkEnd_)) blinkOn_ = false;
        if (!blinkOn_ && reached(now, nextBlink_)) {
          blinkOn_ = true; blinkEnd_ = now + 120;
          nextBlink_ = now + random(2200, 5500);
        }
        if (blinkOn_) {
#ifdef MIMI_HAS_BLINK
          p.asset = pick(MIMI_BLINK);
#else
          dy += 2;                                        // cheap blink: tiny dip
#endif
        }
        break;
      }
      case Mood::Happy: {
        p.asset = pick(MIMI_HAPPY);
        uint32_t t = now - tapStart_;
        if (t < 440) {                                    // double bounce, 6px each
          float u = (float)(t % 220) / 220.0f;
          dy = -(int)lroundf(6.0f * 4.0f * u * (1.0f - u));
        } else {
          dy = sineStep(now, 800, 2);
        }
        break;
      }
      case Mood::Purr:
        p.asset = pick(MIMI_HAPPY);
        p.tint = kPurple; p.tintAmt = 70;                 // soft purple glow
        dx = sineStep(now, 1600, 3);                      // slow sway
        dy = sineStep(now, 1200, 1);
        break;
      case Mood::Dizzy: {
        p.asset = pick(MIMI_BUSTED);
        uint32_t t = now - moodSince_;
        if (t < 600) dx = ((t / 50) & 1) ? 2 : -2;        // rattle, then settle
        break;
      }
      case Mood::Hot:
        p.tint = kWarm;
        p.tintAmt = (uint8_t)(45 + sineStep(now, 1000, 15));
        dy = sineStep(now, 600, 2);                       // slightly quicker bob
        break;
      case Mood::Alarm:
        p.asset = ((now / 160) & 1) ? pick(MIMI_SURPRISED, MIMI_BUSTED) : pick(MIMI_DISGUISED);
        dx = ((now / 80) & 1) ? 3 : -3;                   // X +-3px every 80ms
        break;
      case Mood::Sleep:
        p.asset = pick(MIMI_SLEEPING);
        dy = sineStep(now, 2400, 1);
        break;
      case Mood::Vibe: {
        p.asset = pick(MIMI_MINI);
        p.scale = (MIMI_HAS_MINI_FLAG) ? (uint8_t)MIMI_MINI_SCALE : 1;
        float u = (float)(now % 500) / 500.0f;            // bounce every ~500ms
        dy = -(int)lroundf(5.0f * 4.0f * u * (1.0f - u));
        break;
      }
    }

    rw_ = p.asset->w * p.scale;
    rh_ = p.asset->h * p.scale;
    rx_ = (MIMI_CANVAS_W - rw_) / 2 + dx;
    ry_ = MIMI_CANVAS_H - MIMI_BASELINE_PAD - rh_ + dy;
    return p;
  }

#ifdef MIMI_HAS_MINI
  static constexpr bool MIMI_HAS_MINI_FLAG = true;
#else
  static constexpr bool MIMI_HAS_MINI_FLAG = false;
#endif

  // ---- nearest-neighbour blit from flash into the canvas -------------------
  static uint16_t blend565(uint16_t a, uint16_t b, uint8_t amt) {
    uint32_t k = amt, inv = 256 - amt;
    uint32_t r = (((a >> 11) & 31) * inv + ((b >> 11) & 31) * k) >> 8;
    uint32_t g = (((a >> 5) & 63) * inv + ((b >> 5) & 63) * k) >> 8;
    uint32_t bl = ((a & 31) * inv + (b & 31) * k) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | bl);
  }

  void blit(const MimiAsset& a, int rx, int ry, uint8_t s, uint16_t tint, uint8_t amt) {
    if (!a.data) return;
    const int W = MIMI_CANVAS_W, H = MIMI_CANVAS_H;
#if !MIMI_USE_FILLRECT
    uint16_t* buf = (uint16_t*)canvas_.getPointer();
    if (!buf) return;
#endif
    for (int sy = 0; sy < a.h; ++sy) {
      const int y0 = ry + sy * s;
      if (y0 >= H || y0 + s <= 0) continue;
      const int ya = y0 < 0 ? 0 : y0, yb = (y0 + s > H) ? H : y0 + s;
      for (int sx = 0; sx < a.w; ++sx) {
        uint16_t c = pgm_read_word(&a.data[sy * a.w + sx]);
        if (c == MIMI_TRANSPARENT) continue;
        if (amt) c = blend565(c, tint, amt);
        const int x0 = rx + sx * s;
        if (x0 >= W || x0 + s <= 0) continue;
        const int xa = x0 < 0 ? 0 : x0, xb = (x0 + s > W) ? W : x0 + s;
#if MIMI_USE_FILLRECT
        canvas_.fillRect(xa, ya, xb - xa, yb - ya, c);
#else
#if MIMI_SWAP_BYTES
        const uint16_t cs = (uint16_t)((c >> 8) | (c << 8));
#else
        const uint16_t cs = c;
#endif
        for (int yy = ya; yy < yb; ++yy) {
          uint16_t* row = buf + yy * W;
          for (int xx = xa; xx < xb; ++xx) row[xx] = cs;
        }
#endif
      }
    }
  }

  // ---- particles -------------------------------------------------------------
  void spawn(PType t, float x, float y, float vx, float vy, uint16_t life) {
    for (auto& p : pool_) {
      if (p.type != PType::None) continue;
      p.type = t; p.x = x; p.y = y; p.vx = vx; p.vy = vy;
      p.phase = (float)random(0, 628) / 100.0f; p.age = 0; p.life = life;
      return;
    }
  }
  void spawnHeart() {
    spawn(PType::Heart, rx_ + rw_ * 0.80f + random(-4, 5), ry_ + rh_ * 0.12f, 6, -26, 1100);
  }

  void emit(uint32_t now) {
    if (!reached(now, nextEmit_)) return;
    const float cx = rx_ + rw_ * 0.80f + random(-4, 5);   // just above the right "ear"
    const float top = ry_ + rh_ * 0.12f;
    const float dropX = rx_ + rw_ * (random(25, 76) / 100.0f);
    switch (mood_) {
      case Mood::Happy: spawn(PType::Heart, cx, top, 6, -26, 1100); nextEmit_ = now + 450; break;
      case Mood::Purr:  spawn(PType::Heart, cx, top, 4, -18, 1400); nextEmit_ = now + 800; break;
      case Mood::Sleep: spawn(PType::Zed, cx, top, 8, -10, 1800);   nextEmit_ = now + 1100; break;
      case Mood::Vibe:  spawn(PType::Note, cx, top, 6, -20, 1500);  nextEmit_ = now + 600; break;
      case Mood::Hot:
        spawn(PType::Drop, dropX, ry_ + rh_ * 0.10f, (float)random(-20, 21), -35, 750);
        nextEmit_ = now + 350; break;
      case Mood::Dizzy:
        spawn(PType::Drop, dropX, ry_ + rh_ * 0.10f, (float)random(-20, 21), -35, 750);
        nextEmit_ = now + 500; break;
      default: nextEmit_ = now + 200; break;
    }
  }

  void stepParticles(uint32_t dtms) {
    const float dt = dtms / 1000.0f;
    for (auto& p : pool_) {
      if (p.type == PType::None) continue;
      p.age += dtms;
      if (p.age >= p.life) { p.type = PType::None; continue; }
      if (p.type == PType::Drop) {
        p.vy += 140.0f * dt;                              // gravity
        p.x += p.vx * dt;
      } else {
        p.x += (p.vx + 9.0f * sinf(p.age * 0.007f + p.phase)) * dt;   // gentle wobble
      }
      p.y += p.vy * dt;
    }
  }

  void drawParticles() {
    for (const auto& p : pool_) {
      if (p.type == PType::None) continue;
      if (p.life - p.age < 300 && (frameNo_ & 1)) continue;          // flicker out
      const mimi_detail::Glyph& g = mimi_detail::kGlyphs[(uint8_t)p.type];
      const int gs = MIMI_GLYPH_SCALE;
      const int ox = (int)p.x - (g.w * gs) / 2, oy = (int)p.y - (g.h * gs) / 2;
      for (int r = 0; r < g.h; ++r) {
        const uint8_t bits = pgm_read_byte(&g.rows[r]);
        for (int c = 0; c < g.w; ++c)
          if ((bits >> (g.w - 1 - c)) & 1)
            canvas_.fillRect(ox + c * gs, oy + r * gs, gs, gs, g.color);
      }
    }
  }

  // ---- state ----------------------------------------------------------------------
  TFT_eSPI& tft_;
  TFT_eSprite canvas_;
  int16_t x_ = 0, y_ = 0;
  SoundCb soundCb_ = nullptr;

  Mood mood_ = Mood::Idle;
  uint32_t moodSince_ = 0, lastFrame_ = 0, frameNo_ = 0;
  uint32_t tapStart_ = 0, tapUntil_ = 0, dizzyUntil_ = 0;
  uint32_t nextEmit_ = 0, nextBlink_ = 0, blinkEnd_ = 0, lastAlarmSnd_ = 0;
  bool tapOn_ = false, dizzyOn_ = false, blinkOn_ = false;
  bool held_ = false, hot_ = false, alarm_ = false, faceDown_ = false, vibing_ = false;

  int rx_ = 0, ry_ = 0, rw_ = 0, rh_ = 0;   // last drawn sprite rect (canvas coords)
  Particle pool_[kMaxParticles];
};
