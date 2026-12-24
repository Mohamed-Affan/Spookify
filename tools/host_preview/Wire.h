#pragma once
#include <Arduino.h>
// host-preview mock of the MPU6050 on I2C: returns g_ax/g_ay/g_az (in g) as the +-2 g raw registers
extern float g_ax, g_ay, g_az; extern bool g_mpu_present;
struct WireMock {
  uint8_t buf[6]; int idx = 0;
  void begin() {} void beginTransmission(int) {} int write(int) { return 1; }
  int endTransmission(bool = true) { return g_mpu_present ? 0 : 2; }
  int requestFrom(int, int n) {
    if (!g_mpu_present) return 0;
    float v[3] = {g_ax, g_ay, g_az};
    for (int i = 0; i < 3; i++) { int16_t r = (int16_t)(v[i] * 16384.0f); buf[i * 2] = (r >> 8) & 255; buf[i * 2 + 1] = r & 255; }
    idx = 0; return n;
  }
  int read() { return buf[idx++ % 6]; }
};
extern WireMock Wire;
