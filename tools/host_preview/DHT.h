#pragma once
#include <Arduino.h>
#define DHT11 11
extern float g_temp, g_humi;
struct DHT{ DHT(int,int){} void begin(){} float readTemperature(){ return g_temp; } float readHumidity(){ return g_humi; } };
