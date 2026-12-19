# Spookify 👻

A pocket-sized **ESP32 desk bot** with a Mimikyu mascot. It's a desk clock, a stopwatch, a room weather station, a BLE music remote and a tiny virtual pet, all on one 1.8" screen. Rotate it to switch modes, wave your hand to control music, and tap or pet the Mimikyu to play with it.

> Fan project. Mimikyu is a Pokémon character owned by Nintendo / Creatures Inc. / GAME FREAK inc. This project is non-commercial and not affiliated with them.

---

## Features

| # | Feature | Status |
|---|---------|--------|
| 1 | **Clock + room temperature + humidity** (DHT11) | 🟡 Sensor read done, clock UI planned |
| 2 | **Rotate to change mode**: Clock → Stopwatch → Desk Buddy → Clock (MPU6050) | 🟡 IMU read done, mode switching planned |
| 3 | **BLE phone link**: time, date, day, now-playing song, WhatsApp notification pop-ups | 🔲 Planned |
| 4 | **Gesture music control**: next, previous, play/pause (APDS-9960) | 🔲 Planned |
| 5 | **Touch interaction** with the Mimikyu (TTP223) | ✅ Working |
| 6 | **Rock-Paper-Scissors** against Mimikyu using hand gestures | 🔲 Stretch goal |

✅ working in the repo · 🟡 partly done · 🔲 planned

### Modes

**1. Clock mode (default)**: shows time, date, and live room temperature and humidity.

**2. Stopwatch mode**: rotate the bot once from clock mode. Touch to start/stop and reset.

**3. Desk Buddy mode**: rotate again. Mimikyu takes over the screen and reacts to you:

| Input | Reaction |
|-------|----------|
| Short tap | Happy bounce, chirp and a floating heart |
| Hold (> 0.6 s) | Purring while being petted |
| Shake | Dizzy, with a rattle sound |
| Face-down | Falls asleep, with a lullaby |
| Room ≥ 32 °C | Overheated (clears at ≤ 30 °C) |
| Alarm | Flashing border and alarm tune |
| Music playing | Vibing, with floating notes |

Rotate once more to return to Clock mode.

### BLE and gestures (planned)

- Phone connects over BLE and syncs time, date and weekday.
- Shows the current song title and artist while music plays.
- Shows incoming notifications (WhatsApp) as a pop-up on the screen.
- Swipe left/right over the APDS-9960 for previous/next track, swipe up/down or wave for play/pause.
- In Rock-Paper-Scissors mode, the gesture sensor reads your move and Mimikyu answers.

---

## Hardware

| Part | Role |
|------|------|
| ESP32 Dev Module | Main controller (Wi-Fi + BLE) |
| 1.8" TFT, 8-pin (ST7735, SPI) | Display |
| MPU6050 | Rotation, shake and face-down detection |
| DHT11 | Temperature and humidity |
| APDS-9960 | Gesture and proximity sensing |
| TTP223 touch sensor | Tap and pet input |
| Passive buzzer | Sound effects and alarm |

### Wiring

Pins used by the current sketch (`BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`):

| Part | Pin | ESP32 GPIO |
|------|-----|-----------|
| TTP223 | OUT | 27 |
| Buzzer | + | 25 |
| DHT11 | DATA | 4 |
| MPU6050 | SDA / SCL | 21 / 22 (I²C, address `0x68`) |
| APDS-9960 | SDA / SCL | 21 / 22 (same I²C bus, address `0x39`) |
| TFT | SCK, MOSI, CS, DC, RST, LED | set in `User_Setup.h` for TFT_eSPI |

Notes:
- MPU6050 and APDS-9960 share the I²C bus, since they use different addresses.
- Power the TFT backlight and sensors from 3.3 V unless your modules say otherwise.
- Pick TFT pins that don't clash with the GPIOs above (e.g. GPIO 4).

---

## Software setup

1. Install the **ESP32 board package** in Arduino IDE (board: *ESP32 Dev Module*).
2. Install libraries:
   - **TFT_eSPI**: a copy is included as `TFT_eSPI.zip` in this repo. Edit its `User_Setup.h` for your 1.8" ST7735 and wiring.
   - **DHT sensor library** (Adafruit), plus *Adafruit Unified Sensor*.
   - For the planned features: an APDS-9960 library (e.g. SparkFun or Adafruit) and the built-in ESP32 BLE library.
3. Open `BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`. The folder must also contain `SpriteAnimator.h` and `mimikyu_sprites.h`.
4. Select the right port, then upload.

---

## Repo layout

```
Spookify/
├── BuddyBot/
│   └── mimikyu_buddy/
│       ├── mimikyu_buddy.ino     # main sketch: touch, IMU, DHT, buzzer wiring
│       ├── SpriteAnimator.h      # Mimikyu moods, animations, particles, sounds
│       └── mimikyu_sprites.h     # sprite data
├── TFT_eSPI.zip                  # display library
├── LICENSE
└── README.md
```

---

## Roadmap

- [ ] Clock / temperature / humidity screen
- [ ] Rotation-based mode switching (Clock → Stopwatch → Buddy)
- [ ] Stopwatch
- [ ] BLE time sync and now-playing display
- [ ] WhatsApp notification pop-ups
- [ ] APDS-9960 gesture music control
- [ ] Rock-Paper-Scissors
- [ ] 3D-printed enclosure

---

## License

See [LICENSE](LICENSE).
