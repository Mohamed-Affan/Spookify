#pragma once
#include <Arduino.h>
// host-preview mock of the MPU6050 on I2C. Register aware: it remembers what the sketch writes (range, sleep bit,
// reset), returns WHO_AM_I, and serves the accelerometer registers from g_ax/g_ay/g_az (in g) scaled to the
// configured range, with SATURATION at full scale (like the real chip) and optional noise (g_noise, in g).
// A sleeping chip (PWR_MGMT_1 bit 6) returns zeros, so a missing wake-up is caught.
extern int g_apds_level; extern uint8_t g_apds_data[32][4]; extern bool g_apds_hover;   // scripted APDS-9960 gesture FIFO at 0x39
extern float g_ax, g_ay, g_az, g_noise; extern bool g_mpu_present; extern int g_mpu_fail_reads; extern uint8_t g_mpu_who;
struct WireMock {
  uint8_t regs[256]; uint8_t buf[160]; int idx = 0, len = 0, txn = 0, addr = 0x68; uint8_t ptr = 0; bool inited = false;
  void powerOn() { memset(regs, 0, sizeof regs); regs[0x6B] = 0x40; inited = true; }   // chip powers up asleep
  void begin() { if (!inited) powerOn(); }
  void beginTransmission(int a) { addr = a; txn = 0; if (!inited) powerOn(); }
  int write(int b) {
    if (txn == 0) ptr = (uint8_t)b;
    else {
      uint8_t r = (uint8_t)(ptr + txn - 1); regs[r] = (uint8_t)b;
      if (r == 0x6B && (b & 0x80)) { memset(regs, 0, sizeof regs); regs[0x6B] = 0x40; }   // device reset
    }
    txn++; return 1;
  }
  int endTransmission(bool = true) { return (addr == 0x39 || g_mpu_present) ? 0 : 2; }
  int requestFrom(int a, int n) {
    if (a == 0x39) {                                   // APDS-9960: GSTATUS 0xAF, GFLVL 0xAE, GFIFO 0xFC..
      if (g_apds_hover) { g_apds_level = 1; g_apds_data[0][0] = 200; g_apds_data[0][1] = 10; g_apds_data[0][2] = 128; g_apds_data[0][3] = 128; }   // endless one-sided signal
      for (int k = 0; k < n && k < 160; k++) {
        if (ptr == 0xAF) buf[k] = g_apds_level > 0 ? 1 : 0;
        else if (ptr == 0xAE) buf[k] = (uint8_t)g_apds_level;
        else if (ptr == 0xFC) buf[k] = g_apds_data[(k / 4) & 31][k % 4];
        else buf[k] = 0;
      }
      if (ptr == 0xFC && !g_apds_hover) g_apds_level = 0;   // the FIFO is drained by reading it
      idx = 0; len = n; return n;
    }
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
