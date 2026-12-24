#pragma once
// host-preview mock of the ESP32 BLE Arduino library: just enough to compile home_ble_v1 and to
// let a scenario "write" to the time characteristic (g_ble_char) and connect/disconnect (g_ble_server).
#include <string>
#include <stdint.h>
struct BLEServer; struct BLECharacteristic;
struct BLEServerCallbacks { virtual ~BLEServerCallbacks() {} virtual void onConnect(BLEServer*) {} virtual void onDisconnect(BLEServer*) {} };
struct BLECharacteristicCallbacks { virtual ~BLECharacteristicCallbacks() {} virtual void onWrite(BLECharacteristic*) {} };
struct BLECharacteristic {
  enum { PROPERTY_WRITE = 1, PROPERTY_WRITE_NR = 2, PROPERTY_READ = 4, PROPERTY_NOTIFY = 8 };
  BLECharacteristicCallbacks* cb = nullptr; std::string value;
  void setCallbacks(BLECharacteristicCallbacks* c) { cb = c; }
  std::string getValue() { return value; }
  void mockWrite(const std::string& v) { value = v; if (cb) cb->onWrite(this); }
};
struct BLEService { BLECharacteristic ch; BLECharacteristic* createCharacteristic(const char*, uint32_t) { return &ch; } void start() {} };
struct BLEServer { BLEServerCallbacks* cb = nullptr; BLEService svc;
  void setCallbacks(BLEServerCallbacks* c) { cb = c; } BLEService* createService(const char*) { return &svc; }
  void mockConnect() { if (cb) cb->onConnect(this); } void mockDisconnect() { if (cb) cb->onDisconnect(this); } };
struct BLEAdvertising { void addServiceUUID(const char*) {} void setScanResponse(bool) {} };
extern BLEServer g_ble_server;
struct BLEDevice {
  static void init(const char*) {} static BLEServer* createServer() { return &g_ble_server; }
  static BLEAdvertising* getAdvertising() { static BLEAdvertising a; return &a; } static void startAdvertising() {}
};
