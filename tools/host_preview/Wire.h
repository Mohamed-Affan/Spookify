#pragma once
#include <Arduino.h>
// host-preview mock of the MPU6050 on I2C. Register aware: it remembers what the sketch writes (range, sleep bit,
// reset), returns WHO_AM_I, and serves the accelerometer registers from g_ax/g_ay/g_az (in g) scaled to the
// configured range, with SATURATION at full scale (like the real chip) and optional noise (g_noise, in g).
// A sleeping chip (PWR_MGMT_1 bit 6) returns zeros, so a missing wake-up is caught.
extern float g_ax, g_ay, g_az, g_noise; extern bool g_mpu_present; extern int g_mpu_fail_reads; extern uint8_t g_mpu_who;
struct WireMock {
  uint8_t regs[256]; uint8_t buf[16]; int idx = 0, len = 0, txn = 0; uint8_t ptr = 0; bool inited = false;
  void powerOn() { memset(regs, 0, sizeof regs); regs[0x6B] = 0x40; inited = true; }   // chip powers up asleep
  void begin() { if (!inited) powerOn(); }
  void beginTransmission(int) { txn = 0; if (!inited) powerOn(); }
  int write(int b) {
    if (txn == 0) ptr = (uint8_t)b;
    else {
      uint8_t r = (uint8_t)(ptr + txn - 1); regs[r] = (uint8_t)b;
      if (r == 0x6B && (b & 0x80)) { memset(regs, 0, sizeof regs); regs[0x6B] = 0x40; }   // device reset
    }
    txn++; return 1;
  }
  int endTransmission(bool = true) { return g_mpu_present ? 0 : 2; }
  int requestFrom(int, int n) {
    if (!g_mpu_present) return 0;
    if (g_mpu_fail_reads > 0) { g_mpu_fail_reads--; return 0; }
    bool asleep = regs[0x6B] & 0x40; int fs = (regs[0x1C] >> 3) & 3; float lsb = 16384.0f / (float)(1 << fs);
    float v[3] = {g_ax, g_ay, g_az};
    int16_t acc[3];
    for (int i = 0; i < 3; i++) {
      float g = v[i] + (g_noise > 0 ? ((rand() % 2001) - 1000) / 1000.0f * g_noise : 0.0f);
      float r = g * lsb; if (r > 32767) r = 32767; if (r < -32768) r = -32768;
      acc[i] = asleep ? 0 : (int16_t)r;
    }
    for (int k = 0; k < n && k < 16; k++) {
      uint8_t a = (uint8_t)(ptr + k);
      if (a >= 0x3B && a <= 0x40) { int ax = (a - 0x3B) / 2; buf[k] = ((a - 0x3B) % 2 == 0) ? ((acc[ax] >> 8) & 255) : (acc[ax] & 255); }
      else if (a == 0x75) buf[k] = g_mpu_who;
      else buf[k] = regs[a];
    }
    idx = 0; len = n; return n;
  }
  int available() { return idx < len ? len - idx : 0; }
  int read() { return idx < len ? buf[idx++] : -1; }
};
extern WireMock Wire;
