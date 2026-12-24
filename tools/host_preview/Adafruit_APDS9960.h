#pragma once
#include <Arduino.h>
// host-preview mock: the driver sets g_apds_gesture, readGesture() returns it once
#define APDS9960_UP 1
#define APDS9960_DOWN 2
#define APDS9960_LEFT 3
#define APDS9960_RIGHT 4
extern int g_apds_gesture;
struct Adafruit_APDS9960 { bool begin() { return true; } void enableProximity(bool) {} void enableGesture(bool) {}
  uint8_t readGesture() { int g = g_apds_gesture; g_apds_gesture = 0; return g; } };
