#pragma once
// host-preview mock of ESP32 Preferences, kept in a text file (prefs_mock.txt in the working directory) so that a
// value saved by one run of a driver is still there in the next run, like flash across a reboot.
// Keys are stored as "namespace/key"; values are text ("f<number>" for numbers, "b<hex>" for byte blobs).
#include <map>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
struct Preferences {
  std::map<std::string, std::string> m; std::string ns;
  std::string file() { return "prefs_mock.txt"; }
  void load() {
    m.clear(); FILE* f = fopen(file().c_str(), "r"); if (!f) return;
    char k[96], v[512]; while (fscanf(f, "%95s %511s", k, v) == 2) m[k] = v; fclose(f);
  }
  bool begin(const char* n, bool = false) { ns = n; load(); return true; }
  void flush() { FILE* f = fopen(file().c_str(), "w"); if (!f) return; for (auto& kv : m) fprintf(f, "%s %s\n", kv.first.c_str(), kv.second.c_str()); fclose(f); }
  void end() {}
  std::string key(const char* k) { return ns + "/" + k; }
  void clear() { std::string p = ns + "/"; for (auto i = m.begin(); i != m.end();) { if (i->first.compare(0, p.size(), p) == 0) i = m.erase(i); else ++i; } flush(); }
  bool remove(const char* k) { bool r = m.erase(key(k)) > 0; flush(); return r; }
  float getFloat(const char* k, float d) { auto i = m.find(key(k)); return (i == m.end() || i->second[0] != 'f') ? d : (float)atof(i->second.c_str() + 1); }
  bool getBool(const char* k, bool d) { return getFloat(k, d ? 1.f : 0.f) != 0; }
  uint8_t getUChar(const char* k, uint8_t d) { return (uint8_t)getFloat(k, d); }
  void putFloat(const char* k, float v) { char b[48]; snprintf(b, sizeof b, "f%.9g", v); m[key(k)] = b; flush(); }
  void putBool(const char* k, bool v) { putFloat(k, v); }
  void putUChar(const char* k, uint8_t v) { putFloat(k, v); }
  size_t putBytes(const char* k, const void* p, size_t n) {
    std::string s = "b"; char h[3]; for (size_t i = 0; i < n; i++) { snprintf(h, 3, "%02x", ((const uint8_t*)p)[i]); s += h; }
    m[key(k)] = s; flush(); return n;
  }
  size_t getBytes(const char* k, void* p, size_t max) {
    auto i = m.find(key(k)); if (i == m.end() || i->second[0] != 'b') return 0;
    size_t n = (i->second.size() - 1) / 2; if (n > max) return 0;
    for (size_t j = 0; j < n; j++) { unsigned v = 0; sscanf(i->second.c_str() + 1 + 2 * j, "%2x", &v); ((uint8_t*)p)[j] = (uint8_t)v; }
    return n;
  }
};
