#pragma once
// host-preview mock of ESP32 Preferences, kept in a text file (prefs_mock.txt in the working directory) so that a
// value saved by one run of a driver is still there in the next run, like flash across a reboot.
#include <map>
#include <string>
#include <stdio.h>
#include <stdint.h>
struct Preferences {
  std::map<std::string, float> m; std::string ns;
  std::string file() { return "prefs_mock.txt"; }
  bool begin(const char* n, bool = false) {
    ns = n; m.clear(); FILE* f = fopen(file().c_str(), "r"); if (!f) return true;
    char k[64]; float v; while (fscanf(f, "%63s %f", k, &v) == 2) m[k] = v; fclose(f); return true;
  }
  void flush() { FILE* f = fopen(file().c_str(), "w"); if (!f) return; for (auto& kv : m) fprintf(f, "%s %.9g\n", kv.first.c_str(), kv.second); fclose(f); }
  void end() {}
  void clear() { m.clear(); flush(); }
  float getFloat(const char* k, float d) { auto i = m.find(k); return i == m.end() ? d : i->second; }
  bool getBool(const char* k, bool d) { auto i = m.find(k); return i == m.end() ? d : i->second != 0; }
  uint8_t getUChar(const char* k, uint8_t d) { auto i = m.find(k); return i == m.end() ? d : (uint8_t)i->second; }
  void putFloat(const char* k, float v) { m[k] = v; flush(); } void putBool(const char* k, bool v) { m[k] = v; flush(); } void putUChar(const char* k, uint8_t v) { m[k] = v; flush(); }
};
