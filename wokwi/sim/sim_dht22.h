// Simulation shim (Wokwi only). Force-included into the sketch sources by
// platformio.ini (build_src_flags), never into library code.
//
// Wokwi has a DHT22 part but no DHT11. A DHT22 sends 16-bit values (x10), a DHT11
// sends 8-bit integers, so the Adafruit library would decode a Wokwi DHT22 as
// garbage if the sketch asks for a DHT11. This makes `DHT dht(PIN, DHT11)` in the
// sketches behave as DHT22, so the sketches stay identical to the real hardware build.
#pragma once
#include <DHT.h>
#undef  DHT11
#define DHT11 DHT22
