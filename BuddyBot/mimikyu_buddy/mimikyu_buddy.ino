// mimikyu_buddy.ino - wiring example for SpriteAnimator.h
// Folder must contain: mimikyu_buddy.ino, SpriteAnimator.h, mimikyu_sprites.h
// Libraries: TFT_eSPI (configured in User_Setup.h), "DHT sensor library" (Adafruit)
#include <Wire.h>
#include <DHT.h>
#include <TFT_eSPI.h>
#include "SpriteAnimator.h"

// ---- pins (change to match your wiring) ----
constexpr uint8_t PIN_TOUCH  = 33;   // TTP223 OUT (GPIO 27 is the TFT DC pin)
constexpr uint8_t PIN_BUZZER = 25;   // piezo +
constexpr uint8_t PIN_DHT    = 26;   // DHT11 data
constexpr uint8_t MPU_ADDR   = 0x68; // MPU-6050 on default I2C (SDA 21, SCL 22)

TFT_eSPI tft;
SpriteAnimator buddy(tft);
DHT dht(PIN_DHT, DHT11);

// ---- non-blocking buzzer: sequences of {frequency Hz (0 = rest), duration ms} ----
struct Note { uint16_t f, ms; };
static const Note S_CHIRP[]  = {{660, 70}, {990, 90}, {0, 0}};
static const Note S_PURR[]   = {{110, 60}, {130, 60}, {110, 60}, {130, 60}, {0, 0}};
static const Note S_RATTLE[] = {{900, 40}, {0, 20}, {800, 40}, {0, 20}, {650, 40}, {0, 20}, {500, 60}, {0, 0}};
static const Note S_WARN[]   = {{1200, 150}, {0, 0}};
static const Note S_ALARM[]  = {{880, 120}, {0, 40}, {1175, 120}, {0, 40}, {1568, 160}, {0, 0}};
static const Note S_LULLABY[]= {{523, 250}, {392, 400}, {0, 0}};
const Note* seq = nullptr; uint8_t seqIdx = 0; uint32_t seqNext = 0;

void buzzTone(uint16_t f) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWriteTone(PIN_BUZZER, f);
#else
  ledcWriteTone(0, f);
#endif
}
void startSeq(const Note* s) { seq = s; seqIdx = 0; seqNext = 0; }
void buzzerUpdate(uint32_t now) {
  if (!seq || (int32_t)(now - seqNext) < 0) return;
  if (seq[seqIdx].ms == 0) { buzzTone(0); seq = nullptr; return; }
  buzzTone(seq[seqIdx].f);
  seqNext = now + seq[seqIdx].ms;
  ++seqIdx;
}
void onSound(SpriteAnimator::Sound s) {
  using S = SpriteAnimator::Sound;
  switch (s) {
    case S::ChirpUp:    startSeq(S_CHIRP); break;
    case S::Purr:       startSeq(S_PURR); break;
    case S::RattleDown: startSeq(S_RATTLE); break;
    case S::WarnBeep:   startSeq(S_WARN); break;
    case S::Alarm:      startSeq(S_ALARM); break;
    case S::Lullaby:    startSeq(S_LULLABY); break;
    default: break;
  }
}

// ---- MPU-6050 (raw I2C, +-2 g) ----
bool readAccel(float& ax, float& ay, float& az) {
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 6) != 6) return false;
  int16_t x = (Wire.read() << 8) | Wire.read();
  int16_t y = (Wire.read() << 8) | Wire.read();
  int16_t z = (Wire.read() << 8) | Wire.read();
  ax = x / 16384.0f; ay = y / 16384.0f; az = z / 16384.0f;
  return true;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(MPU_ADDR); Wire.write(0x6B); Wire.write(0); Wire.endTransmission();  // wake
  dht.begin();
  pinMode(PIN_TOUCH, INPUT);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(PIN_BUZZER, 2000, 8);
#else
  ledcSetup(0, 2000, 8); ledcAttachPin(PIN_BUZZER, 0);
#endif

  tft.init(); tft.setRotation(0); tft.fillScreen(TFT_BLACK);
  Serial.printf("largest free block before canvas: %u bytes\n", ESP.getMaxAllocHeap());
  if (!buddy.begin((tft.width() - MIMI_CANVAS_W) / 2, (tft.height() - MIMI_CANVAS_H) / 2)) {
    Serial.println("canvas allocation failed - shrink MIMI_CANVAS_W/H");
    while (true) delay(1000);
  }
  buddy.setSoundCallback(onSound);
}

void loop() {
  const uint32_t now = millis();

  // TTP223: short press = tap, held > 600 ms = petting
  static bool down = false, petting = false; static uint32_t downAt = 0;
  bool t = digitalRead(PIN_TOUCH);
  if (t && !down) { down = true; downAt = now; }
  if (down && t && !petting && now - downAt > 600) { petting = true; buddy.setPetting(true); }
  if (!t && down) {
    down = false;
    if (petting) { petting = false; buddy.setPetting(false); }
    else buddy.onTap(now);
  }

  // MPU-6050 every 20 ms: shake and face-down (flip the az sign if your mounting differs)
  static uint32_t nextImu = 0, lastShake = 0, downSince = 0;
  if ((int32_t)(now - nextImu) >= 0) {
    nextImu = now + 20;
    float ax, ay, az;
    if (readAccel(ax, ay, az)) {
      float mag = sqrtf(ax * ax + ay * ay + az * az);
      if (fabsf(mag - 1.0f) > 0.9f && now - lastShake > 1000) { lastShake = now; buddy.onShake(now); }
      if (az < -0.8f) { if (!downSince) downSince = now; buddy.setFaceDown(now - downSince > 800); }
      else { downSince = 0; buddy.setFaceDown(false); }
    }
  }

  // DHT11 every 5 s, with hysteresis
  static uint32_t nextDht = 0; static bool hot = false;
  if ((int32_t)(now - nextDht) >= 0) {
    nextDht = now + 5000;
    float tc = dht.readTemperature();
    if (!isnan(tc)) { if (tc >= 32.0f) hot = true; else if (tc <= 30.0f) hot = false; buddy.setOverheated(hot); }
  }

  // Alarm / Spotify: drive from your own code, e.g. buddy.setAlarm(true); buddy.setVibing(true);

  buzzerUpdate(now);
  buddy.update(now);
}
