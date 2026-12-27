# Spookify in Wokwi (simulation)

Circuit + firmware simulation of the Spookify hardware. **Not built or run yet** (see "Untested").

## Use it (VS Code)
1. Install VS Code, the **PlatformIO** extension and the **Wokwi for VS Code** extension (free licence from the Wokwi login prompt).
2. Open the `wokwi/` folder.
3. Pick the sketch in `platformio.ini` (`src_dir`, one line): `home_screen_v1`, `song_testv1` or `mimikyu_buddy`.
4. PlatformIO: **Build**. Then F1 -> **Wokwi: Start Simulator**. `diagram.json` shows the wiring.

## Wiring (same as the real bot)
| Part | Pin | ESP32 |
|---|---|---|
| Display CS / RST / D/C / MOSI / SCK | | 5 / 14 / 27 / 23 / 18 |
| Display VCC + LED | | 3V3 (GND to GND) |
| MPU6050 SDA / SCL | | 21 / 22 |
| DHT (sim: DHT22) DATA | | 26 |
| Touch (sim: button + 10k pull-down, active HIGH like the TTP223) | | 33 |
| Buzzer + | | 25 (- to GND) |

## What is different from the real hardware
- **Display**: Wokwi has no ST7735, so it is an ILI9341 (240x320). TFT_eSPI is set to 128x160 via build flags, so the picture sits in the top-left corner. `song_testv1` is landscape (160x128).
- **DHT11 -> DHT22**: Wokwi only has the DHT22. `sim/sim_dht22.h` makes the sketches' `DHT11` act as DHT22 (only for the project's own sources). Sketch code is unchanged.
- **TTP223**: no such part, so a push button does the same job. Click = tap, hold the click = hold.
- **APDS-9960**: no Wokwi part, and no sketch uses it yet, so it is left out.
- **Arduino core**: PlatformIO builds use core 2.0.17 (`espressif32@6.9.0`).

## Trigger things (click the part in the sim)
- MPU6050 `accelZ = -1` -> face down (sleep). `accelX` about 2-3 -> shake.
- DHT temperature >= 32 -> overheat (mimikyu_buddy), back under 30 clears it.
- Home screen: serial monitor `T0830` sets the time.

## Untested
Nothing here has been built or opened in Wokwi. The diagram wiring was only checked by a script against the pin table, and part pin names (`GND.1`, `GND.2`, `D/C`, `1.l`, `2.r`) come from Wokwi docs/examples. If Wokwi shows a red "unknown pin" error, fix that name in `diagram.json`.
