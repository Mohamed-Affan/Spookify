# Spookify PCB (deskbuddy)

Carrier board for the desk bot: the ESP32 and the modules plug into headers. Made in KiCad 10. Open `deskbuddy.kicad_pro`.

| Front | Back |
|---|---|
| ![front](images/front_3d.png) | ![back](images/back_3d.png) |

## Board

- 70 x 100 mm, 2 layers, 0.3 mm tracks
- 4 x M3 mounting holes (3.2 mm)
- **Front:** TFT, touch, gesture
- **Back:** ESP32 DevKit V1 (30 pin), MPU6050, DHT11, buzzer

## Parts

| Ref | Part | Connector |
|---|---|---|
| U1 | ESP32 DevKit V1, 30 pin | custom footprint |
| TFT1 | 1.8" ST7735 TFT, 8 pin | 1x8 socket |
| gesture1 | APDS-9960 module | 1x6 socket |
| MPU6050 | GY-521 module | 1x8 socket |
| touch1 | TTP223 touch module | 1x3 socket |
| dh11 | DHT11 module | 1x3 right-angle socket |
| BZ1 | Buzzer, 12 mm, 7.6 mm pitch | soldered |

## Pinout (from the PCB file)

Header pin 1 is the square pad.

| Header | Pin 1 onwards |
|---|---|
| TFT1 | GND, 3V3, SCK (GPIO18), MOSI (GPIO23), RST (GPIO14), DC (GPIO27), CS (GPIO5), LED (3V3) |
| gesture1 | not connected, GND, 3V3, SDA (GPIO21), SCL (GPIO22), not connected |
| MPU6050 | 3V3, GND, SCL (GPIO22), SDA (GPIO21), pins 5-8 not connected |
| touch1 | 3V3, OUT (GPIO33), GND |
| dh11 | 3V3, DATA (GPIO26), GND |
| BZ1 | + (GPIO25), - (GND) |

These GPIOs match the firmware's wiring table in the main README.

## Check before ordering or etching

- **Module pin order varies by seller.** Compare each module's silkscreen with the table above, especially touch, DHT11 and APDS-9960. A swapped VCC/GND can kill a module.
- **No battery input.** VIN is not connected, so power comes from the ESP32's USB port.
- **No interrupt lines.** The APDS-9960 and MPU6050 INT pins are not routed, so they can't wake the ESP32 from sleep.
- **DRC/ERC were not run** while preparing these docs. Run both in KiCad.

## Files

| Path | What it is |
|---|---|
| `deskbuddy.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | project, schematic, board |
| `lib/` | ESP32 symbol and footprint, 3D models |
| `sym-lib-table`, `fp-lib-table` | point KiCad at `lib/` |
| `prints/front_copper_mono.pdf` | black and white front copper |
| `prints/layers.pdf` | 3 page layer plot |
| `prints/both_sides_colour.pdf` | colour overlay, for reference |
| `images/` | 3D renders |

For etching, print at 100% scale, check the outline measures 70 x 100 mm, and check mirroring for your transfer method.
