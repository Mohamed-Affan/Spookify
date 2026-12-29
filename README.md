# Spookify 👻

A pocket-sized **ESP32 desk bot** with a Mimikyu mascot. It's a desk clock, a focus timer, a room weather station and a tiny virtual pet (BLE music remote planned), all on one 1.8" screen. Rotate it to switch modes, wave your hand to control music, and tap or pet the Mimikyu to play with it.

> Fan project. Mimikyu is a Pokémon character owned by Nintendo / Creatures Inc. / GAME FREAK inc. This project is non-commercial and not affiliated with them.

---

## Features

| # | Feature | Status |
|---|---------|--------|
| 1 | **Clock + room temperature + humidity** (DHT11) with time-of-day scenery | 🟡 Home screen v1 works on the real device (user-tested). Humidity in `spookify_main` is not confirmed on hardware |
| 2 | **Tilt to change mode** (MPU6050, four-pose calibration `C0..C3`): upright = Music, right-side-down = Desk Buddy, upside-down = Focus, left-side-down = Clock | 🟡 In `spookify_main`; full calibration flow not confirmed on hardware |
| 3 | **BLE phone link**: time, date, day, now-playing song, WhatsApp notification pop-ups | 🟡 Time + date sync is in `spookify_main`; now-playing and notifications planned |
| 4 | **Gesture music control**: next, previous, play/pause (APDS-9960) | 🟡 Swipes control the built-in fake songs in `spookify_main` (not hardware-tested); real phone data needs BLE |
| 5 | **Touch interaction** with the Mimikyu (TTP223) | 🟡 Per-mode touch controls in `spookify_main`; Desk Buddy talks back (not hardware-tested) |
| 6 | **Rock-Paper-Scissors** against Mimikyu using hand gestures | 🔲 Stretch goal |

✅ working in the repo · 🟡 partly done · 🔲 planned

### Modes (`BuddyBot/spookify_main`)

Hold the bot in the position shown and it switches by itself. The MPU6050 must see the same pose, standing still, for 0.3 s, so bumps, carrying and shakes don't switch it; lying flat does nothing. **Calibrate the four poses once (below), and again if a screen shows up on the wrong turn: since 2026-12-27 the bot starts uncalibrated and ignores calibrations saved by older firmware.** A short label with the mode name pops up at the bottom.

| Bot position | Mode | Screen |
|--------------|------|--------|
| `C0` Upright | **Music**: dancing Mimikyu with headphones, equalizer, lyrics, fake songs | landscape design |
| `C1` Right-side-down (turned 90° clockwise) | **Desk Buddy**: big Mimikyu that talks to you | portrait design |
| `C2` Upside-down (180°) | **Focus**: full-screen orange countdown timer | landscape design |
| `C3` Left-side-down (turned 90° counter-clockwise) | **Clock**: time, date (after sync), temperature, humidity, scenery, walking Mimikyu | portrait design |

The table is `POSE_MODE` in `spookify_main.ino`: `C0` upright = Music, `C1` right-side-down = Desk Buddy, `C2` upside-down = Focus, `C3` left-side-down = Clock. Rotations are per mode in `common.h` (Clock 2, Buddy 0, Focus 3, Music 1). **Heads-up:** Buddy and Clock are portrait designs and Focus / Music are landscape designs, so Music is drawn sideways when upright, Clock and Buddy sideways in their poses, Focus sideways when upside-down. If a landscape screen is upside-down, send `r`. The bot boots into Clock, then switches once the pose is stable (0.3 s, `POSE_DWELL_MS`). Calibration slots are poses, not modes.

**Touch (TTP223) per mode**

| Mode | Tap | Double tap | Hold |
|------|-----|-----------|------|
| Clock | Mimikyu hops, heart | | 1 s: jump to the next time of day (demo) |
| Music | play / pause | back (restart, or previous song if under 3 s in) | 0.8 s: next song |
| Focus | +1 on the selected digit | select the next digit | 0.8 s: start countdown; hold again to go back to editing |
| Desk Buddy | poke (it answers) | | > 0.6 s: petting, it purrs |

**APDS-9960 (Music mode only):** swipe up = next song, swipe down = back, swipe left or right = play / pause. These can be remapped with the `GESTURE_*` macros in `common.h`, since the sensor's axes are rotated when the bot lies on its side.

**Focus timer:** set MM:SS with touch (it starts at 00:00), or send `F25` on serial, then hold to start. It keeps counting in other modes and alerts when it ends (flashing digits; sound only if `TOUCH_BEEP_ONLY` is 0). Hold stops the alert. A running countdown is kept when you come back to Focus.

**Desk Buddy** says built-in lines in a speech bubble:

| Input | Reaction |
|-------|----------|
| Entering the mode | greets you |
| Tap | "boop!" style lines, heart, chirp; tapping a lot gets it annoyed |
| Hold | purring while being petted, thanks you afterwards |
| Shake | dizzy, stars circle its head, rattle |
| Room ≥ 32 °C (clears at ≤ 30 °C) | sweating, complains about the heat; says so when it cools |
| Face-down | falls asleep, lullaby; wakes when turned back |
| Nothing for 45 s / 90 s | sleepy, then asleep (dimmed); a touch or shake wakes it |
| Time of day, very humid / dry room | occasional chatter |

**Serial monitor (115200, Newline):** `h` help, `T0830` set time, `F30` focus minutes, `M0..M3` force a mode (0 clock, 1 music, 2 focus, 3 buddy), `n` `p` `space` music next/back/play-pause, `m` mute. The buzzer only beeps on touch by default; set `TOUCH_BEEP_ONLY 0` in `common.h` for all sounds.

**Calibrating the MPU6050 (do this once, it is stored in flash and survives power-off)**

The bot remembers how gravity looks in each of the four poses, so it works however the MPU6050 is soldered. Serial monitor at 115200, line ending *Newline*:
1. Send `C0`. Within 4 s stand the bot upright (Music) and hold it still. After about 2 s it prints `C0 saved` (and a short chirp + "cal saved" on screen).
2. Send `C1`, turn the bot so its right side is down (Buddy), hold still. 3. `C2`: upside-down (Focus). 4. `C3`: left side down (Clock).
5. After the fourth it prints the geometry check (upright vs upside-down should be -1.00, right vs left -1.00, upright vs right 0.00). A warning means one pose was held crooked: redo that `Cn`.
- `C?` shows what is calibrated, `CX` (or just `c`) clears everything (falls back to the nominal axes: X right, Y up). Calibrations from older firmware are ignored (`IMPORT_LEGACY_CAL 0`), so calibrate again after updating.
- A calibration is rejected (nothing saved) if the bot moved, gravity doesn't read about 1 g, or the pose looks the same as another one already saved.
- While a `Cn` is running, mode switching is paused so turning the bot into the pose doesn't switch modes.
- `o` streams the live readings every 0.5 s: raw vector, filtered vector, how still it is, the match (dot product, 1.00 = perfect) with each of the four poses, the candidate pose and how long it has been held, the stored calibration, I2C error count and WHO_AM_I.
- If a landscape screen shows upside-down, send `r` (swaps Music's and Focus's rotation 1 <-> 3). If the MPU6050 is not found, use `M0..M3`.
- `x` / `y` / `s` still flip X / flip Y / swap XY, but only matter for poses that are not calibrated; recalibrate after using them.

**What the MPU6050 code does:** full sensor setup at boot (identity check, reset, gyro-PLL clock, 44 Hz low-pass, 100 Hz, ±4 g, readback of the range register) and automatic re-init if the sensor drops off the bus; rejects all-zero / all-ones frames; time-constant low-pass filter; a "still" test so carrying and swinging never count; the pose is the calibrated vector gravity is closest to, accepted at about 32° and kept until about 45° away, with a margin over the second-best pose, a 0.3 s hold and a 0.25 s gap between switches.

### BLE and gestures

Time sync works from the phone (see *BLE time sync* below); `spookify_main` applies it in Clock mode. The rest is planned:

- Shows the current song title and artist while music plays.
- Shows incoming notifications (WhatsApp) as a pop-up on the screen.
- Swipe over the APDS-9960 for previous/next track and play/pause (works on the fake songs already, see Modes).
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

All pins below are ESP32 DevKit GPIO numbers. They match the sketch (`BuddyBot/spookify_main/common.h`) and the TFT_eSPI `User_Setup.h`.

**TFT 1.8" (8-pin, SPI)**

| TFT pin | ESP32 |
|---------|-------|
| VCC | 3.3V |
| GND | GND |
| CS | GPIO 5 |
| RESET / RST | GPIO 14 |
| A0 / DC | GPIO 27 |
| SDA / MOSI | GPIO 23 |
| SCK / SCL | GPIO 18 |
| LED / BLK | 3.3V |

**Sensors and peripherals**

| Component pin | ESP32 |
|---------------|-------|
| APDS-9960 SDA | GPIO 21 |
| APDS-9960 SCL | GPIO 22 |
| APDS-9960 VCC / GND | 3.3V / GND |
| MPU6050 SDA | GPIO 21 |
| MPU6050 SCL | GPIO 22 |
| MPU6050 VCC / GND | 3.3V* / GND |
| DHT11 DATA | GPIO 26 |
| Touch (TTP223) OUT | GPIO 33 |
| Buzzer + | GPIO 25 |
| Buzzer - | GND |

\*Use whatever supply your MPU6050 breakout expects (many accept 3.3 V directly).

**Pin map at a glance**

| GPIO | Used for |
|------|----------|
| 5 | TFT CS |
| 14 | TFT RST |
| 18 | TFT SCK |
| 21 | I²C SDA (MPU6050 + APDS-9960) |
| 22 | I²C SCL (MPU6050 + APDS-9960) |
| 23 | TFT MOSI |
| 25 | Buzzer |
| 26 | DHT11 |
| 27 | TFT DC |
| 33 | Touch sensor |

Notes:
- MPU6050 (`0x68`) and APDS-9960 (`0x39`) share the I²C bus because their addresses differ.
- GPIO 27 is the TFT DC pin, so it must not be used for anything else (the touch sensor is on 33 for this reason).
- The TFT has no MISO line, so it's write-only. Keep `TFT_MISO` as `-1` in `User_Setup.h`.

**`User_Setup.h` for TFT_eSPI** (1.8" ST7735 module; pick the tab variant that matches your screen):

```cpp
#define ST7735_DRIVER
#define TFT_WIDTH  128
#define TFT_HEIGHT 160
#define TFT_MISO -1
#define TFT_MOSI 23
#define TFT_SCLK 18
#define TFT_CS    5
#define TFT_DC   27
#define TFT_RST  14
```

---

## PCB

A 70 x 100 mm, 2-layer carrier board designed in KiCad 10 is in [`kicad/`](kicad/README.md), with pinout, 3D renders and print PDFs. It has no battery input yet (USB power only) and the sensor INT pins are not routed. DRC not checked.

---

## Software setup

1. Install the **ESP32 board package** in Arduino IDE (board: *ESP32 Dev Module*).
2. Install libraries:
   - **TFT_eSPI**: a copy is included as `TFT_eSPI.zip` in this repo. Edit its `User_Setup.h` for your 1.8" ST7735 and wiring.
   - **DHT sensor library** (Adafruit), plus *Adafruit Unified Sensor*.
   - **Adafruit APDS9960 Library** (needed by `spookify_main`).
   - BLE: the built-in ESP32 BLE library. If you get "Sketch too big", choose *Tools > Partition Scheme > Huge APP*.
3. Open `BuddyBot/spookify_main/spookify_main.ino` (all modes in one sketch; the folder holds its `.h` files).
4. Select the right port, then upload.

---

## Clock mode

Sky, sun/moon, stars, clouds, sea and grass change through the day. It shows a 12-hour clock, temperature, humidity and (after a BLE sync) the date, with Mimikyu walking on the grass:

| Time | Mood | What it does |
|------|------|--------------|
| 05:00-11:59 | sleepy | slow walk, long pauses, *zzz* when it stops |
| 12:00-16:59 | okish | normal walk, now and then a hop |
| 17:00-19:59 | okish | normal walk, now and then a hop |
| 20:00-23:59 | energetic | fast walk, lots of hops, sparkles |
| 00:00-04:59 | full sleepy | stays put and sleeps, *zzz* |

Without a sync, the clock starts at the sketch's compile time. Hold touch for 1 s to jump to the next time of day.

---

## BLE time sync

Built into Clock mode. A Bluetooth icon at the top right blinks grey while waiting and turns blue when a phone is connected.

1. Flash `spookify_main`. The bot advertises as **Spookify**.
2. Open `tools/ble_time_sync.html` in Chrome on Android over https (for example via GitHub Pages), tap *Connect and sync* and pick Spookify. iPhone Safari has no Web Bluetooth.
3. Or use **nRF Connect**: open service `5b8d0001-6e1a-4c3b-9f0e-7a1d2c3b4e5f` and write your local time as text (`YYYY-MM-DD HH:MM:SS`) to characteristic `5b8d0002-6e1a-4c3b-9f0e-7a1d2c3b4e5f`.
4. Or set just the time on the serial monitor: `T1410`.

There is no RTC, so sync again after each power-up.

---

## Repo layout

```
Spookify/
├── BuddyBot/spookify_main/
│   ├── spookify_main.ino    # tilt switching, sensors, serial commands
│   ├── common.h             # pins, shared globals, buzzer, font, toast
│   ├── home_mode.h  music_mode.h  focus_mode.h  buddy_mode.h
│   └── *_assets.h           # generated art, don't edit by hand
├── kicad/                   # PCB project (see kicad/README.md)
├── images/                  # screen designs and mascot art
├── tools/                   # asset generators, BLE sync page, PC host preview
├── wokwi/                   # simulation project (still points at removed sketches)
├── TFT_eSPI.zip
├── LICENSE
└── README.md
```

### Images

| File | What it is |
|------|-----------|
| `images/home_screen_128x160.png` | Home screen design (clock, temperature, mascot on grass). Exact TFT size, the design Clock mode is based on |
| `images/home_screen_preview_640x800.png` | Same design at 5x so it's easy to look at |
| `images/home_screen_v1_times_of_day_preview.png` | PC render of the older v1 home screen at six times of day |
| `images/music_screen_160x128.png` | Music screen design (landscape, exact TFT size): neon city, Mimikyu with pink headphones, controls, progress, lyrics, equalizer. Used by Music mode |
| `images/music_screen_preview_800x640.png` | Same design at 5x |
| `images/focus_screen_160x128.png` | Focus Mode screen design (landscape, exact TFT size): an orange digital clock filling the whole screen: hour panel, minutes panel, am/pm labels with an indicator dot (as in the user's sketch). Used by Focus mode in `spookify_main` |
| `images/focus_screen_preview_800x640.png` | Same design at 5x |
| `images/mascot_77x96_transparent.png` | Mimikyu sprite, transparent background, real pixel size. Use this one in code |
| `images/mascot_4x_308x384_transparent.png` | Same sprite at 4x for viewing and editing |
| `images/mascot_transparency_preview.png` | Sprite on a checkerboard, only to show the transparency |

The sprite uses 6 flat colors (no soft edges), so it converts cleanly to RGB565 for TFT_eSPI.

---

## Roadmap

- [x] Home screen v1: clock, temperature, time-of-day scenery, walking mascot (works on the real device)
- [x] Music screen: beat-synced mascot, equalizer, lyrics, touch controls
- [ ] Real now-playing data over BLE for the music screen (track, lyrics, progress) instead of the built-in song
- [x] `spookify_main`: tilt-to-switch (four-pose calibration) Clock / Music / Focus / Buddy, humidity, touch per mode, APDS-9960 swipes on fake songs, talking Desk Buddy (written, PC-simulated, **needs a hardware test**)
- [x] Date on the home screen (after BLE sync)
- [x] Fold BLE time sync into `spookify_main`
- [ ] BLE now-playing display
- [ ] WhatsApp notification pop-ups
- [ ] APDS-9960 gestures controlling the real phone player (needs BLE)
- [ ] Rock-Paper-Scissors
- [ ] 3D-printed enclosure

---

## License

See [LICENSE](LICENSE).

### Debugging a black or frozen screen (serial, 115200, Newline)

- Music screen slow / stuck / flipping play-pause by itself: caused by the Adafruit gesture call blocking the whole loop. `spookify_main` now reads the APDS-9960 itself without blocking (see `apdsPoll()`). Music uses TFT rotation 1 (`ROT_TILT_RIGHT` in `common.h`; it was 3 and showed upside-down on the real panel). If a landscape mode is still upside-down, send `r`.
- `d` prints a stats line every 2 s: mode, rotation, frame buffer size, fps, worst draw / push time, free heap. If it keeps printing with a sane fps while the TFT is black, the loop is fine and the problem is the display link; if it stops, the loop is stuck.
- `i` re-initialises the TFT and redraws the current mode. If the picture comes back, the panel lost its settings (power / wiring), not the firmware.
- Defaults changed after the user's hardware tests on the `chatgpt` branch: Clock and Buddy use TFT rotation 2 (0 was upside-down on the real panel), the buzzer is off (`USE_BUZZER 0` in `common.h`), and one wave over the APDS-9960 triggers at most one action per 0.5 s.

## Wokwi simulation
See `wokwi/README.md`. It still points at the older sketches, which are no longer in this repo, so it needs updating for `spookify_main` before it will build.
