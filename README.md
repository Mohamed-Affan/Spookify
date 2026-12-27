# Spookify 👻

A pocket-sized **ESP32 desk bot** with a Mimikyu mascot. It's a desk clock, a stopwatch, a room weather station, a BLE music remote and a tiny virtual pet, all on one 1.8" screen. Rotate it to switch modes, wave your hand to control music, and tap or pet the Mimikyu to play with it.

> Fan project. Mimikyu is a Pokémon character owned by Nintendo / Creatures Inc. / GAME FREAK inc. This project is non-commercial and not affiliated with them.

---

## Features

| # | Feature | Status |
|---|---------|--------|
| 1 | **Clock + room temperature + humidity** (DHT11) with time-of-day scenery | 🟡 Home screen v1 works on the real device (user-tested). Humidity is new in `spookify_main` (not hardware-tested); clock is not synced yet |
| 2 | **Tilt to change mode** (MPU6050, four-pose calibration `C0..C3`): upright = Clock, right-side-down = Desk Buddy, upside-down = Focus / Stopwatch, left-side-down = Music | 🟡 Written in `spookify_main`, PC-simulated only, **not hardware-tested** |
| 3 | **BLE phone link**: time, date, day, now-playing song, WhatsApp notification pop-ups | 🟡 Time + date + day sync written in the separate `home_ble_v1` sketch (not hardware-tested); now-playing and notifications planned |
| 4 | **Gesture music control**: next, previous, play/pause (APDS-9960) | 🟡 Swipes control the built-in fake songs in `spookify_main` (not hardware-tested); real phone data needs BLE |
| 5 | **Touch interaction** with the Mimikyu (TTP223) | 🟡 Per-mode touch controls in `spookify_main`; Desk Buddy talks back (not hardware-tested) |
| 6 | **Rock-Paper-Scissors** against Mimikyu using hand gestures | 🔲 Stretch goal |

✅ working in the repo · 🟡 partly done · 🔲 planned

### Modes (`BuddyBot/spookify_main`)

Hold the bot in the position shown and it switches by itself. The MPU6050 must see the same pose, standing still, for 0.3 s, so bumps, carrying and shakes don't switch it; lying flat does nothing. **Calibrate the four poses once (below), and again if a screen shows up on the wrong turn: since 2026-12-27 the bot starts uncalibrated and ignores calibrations saved by older firmware.** A short label with the mode name pops up at the bottom.

| Bot position | Mode | Screen |
|--------------|------|--------|
| `C0` Upright | **Clock**: time, temperature, humidity, time-of-day scenery, walking Mimikyu | portrait |
| `C1` Right-side-down (turned 90° clockwise) | **Desk Buddy**: big Mimikyu that talks to you | portrait design |
| `C2` Upside-down (180°) | **Focus**: full-screen orange clock, 25:00 countdown or stopwatch | landscape design |
| `C3` Left-side-down (turned 90° counter-clockwise) | **Music**: dancing Mimikyu with headphones, equalizer, lyrics, fake songs | landscape |

The table is `POSE_MODE` in `spookify_main.ino`: `C0` upright = Clock, `C1` right-side-down = Desk Buddy, `C2` upside-down = Focus, `C3` left-side-down = Music. Rotations are per mode in `common.h` (Clock 2, Buddy 0, Focus 3, Music 3). **Heads-up:** Buddy and Clock are portrait designs and Focus / Music are landscape designs, so Clock is right way up when upright and Music is right way up when turned left, while Buddy is drawn sideways when turned right and Focus sideways when upside-down. If a landscape screen is upside-down, send `r`. The bot boots into Clock, then switches once the pose is stable (0.3 s, `POSE_DWELL_MS`). Calibration slots are poses, not modes.

**Touch (TTP223) per mode**

| Mode | Tap | Double tap | Hold |
|------|-----|-----------|------|
| Clock | Mimikyu hops, heart | | 1 s: jump to the next time of day (demo) |
| Music | play / pause | back (restart, or previous song if under 3 s in) | 0.8 s: next song |
| Focus | start / pause | switch countdown ⇄ stopwatch | 0.8 s: reset (on an already reset countdown it cycles 25 / 15 / 50 / 5 min) |
| Desk Buddy | poke (it answers) | | > 0.6 s: petting, it purrs |

**APDS-9960 (Music mode only):** swipe up = next song, swipe down = back, swipe left or right = play / pause. These can be remapped with the `GESTURE_*` macros in `common.h`, since the sensor's axes are rotated when the bot lies on its side.

**Focus timer:** it keeps running when you tilt to another mode, and rings (buzzer + flashing digits) when it ends, whichever mode you are in. Tap in Focus mode stops the ringing.

**Desk Buddy** says built-in lines in a speech bubble:

| Input | Reaction |
|-------|----------|
| Flipped upside-down | greets you |
| Tap | "boop!" style lines, heart, chirp; tapping a lot gets it annoyed |
| Hold | purring while being petted, thanks you afterwards |
| Shake | dizzy, stars circle its head, rattle |
| Room ≥ 32 °C (clears at ≤ 30 °C) | sweating, complains about the heat; says so when it cools |
| Face-down | falls asleep, lullaby; wakes when turned back |
| Nothing for 45 s / 90 s | sleepy, then asleep (dimmed); a touch or shake wakes it |
| Time of day, very humid / dry room | occasional chatter |

**Serial monitor (115200, Newline):** `T0830` set time, `F30` focus length in minutes, `M0..M3` force a mode (clock, music, focus, buddy), `n` `p` `space` music next/back/play-pause, `m` mute the buzzer.

**Calibrating the MPU6050 (do this once, it is stored in flash and survives power-off)**

The bot remembers how gravity looks in each of the four poses, so it works however the MPU6050 is soldered. Serial monitor at 115200, line ending *Newline*:
1. Send `C0`. Within 4 s stand the bot upright (Clock) and hold it still. After about 2 s it prints `C0 saved` (and a short chirp + "cal saved" on screen).
2. Send `C1`, turn the bot so its right side is down (Buddy), hold still. 3. `C2`: upside-down (Focus). 4. `C3`: left side down (Music).
5. After the fourth it prints the geometry check (upright vs upside-down should be -1.00, right vs left -1.00, upright vs right 0.00). A warning means one pose was held crooked: redo that `Cn`.
- `C?` shows what is calibrated, `CX` (or just `c`) clears everything (falls back to the nominal axes: X right, Y up). A bot that was already calibrated with the earlier `chatgpt`-branch firmware keeps that calibration: on first boot it is imported automatically from the old NVS entry (`spookify` / `imuCal`) into the new store. `CX` / `c` wipe both.
- A calibration is rejected (nothing saved) if the bot moved, gravity doesn't read about 1 g, or the pose looks the same as another one already saved.
- While a `Cn` is running, mode switching is paused so turning the bot into the pose doesn't switch modes.
- `o` streams the live readings every 0.5 s: raw vector, filtered vector, how still it is, the match (dot product, 1.00 = perfect) with each of the four poses, the candidate pose and how long it has been held, the stored calibration, I2C error count and WHO_AM_I.
- If a landscape screen shows upside-down, send `r` (swaps Music's and Focus's rotation 1 <-> 3). If the MPU6050 is not found, use `M0..M3`.
- `x` / `y` / `s` still flip X / flip Y / swap XY, but only matter for poses that are not calibrated; recalibrate after using them.

**What the MPU6050 code does:** full sensor setup at boot (identity check, reset, gyro-PLL clock, 44 Hz low-pass, 100 Hz, ±4 g, readback of the range register) and automatic re-init if the sensor drops off the bus; rejects all-zero / all-ones frames; time-constant low-pass filter; a "still" test so carrying and swinging never count; the pose is the calibrated vector gravity is closest to, accepted at about 32° and kept until about 45° away, with a margin over the second-best pose, a 0.7 s hold and a 0.6 s gap between switches.

### BLE and gestures (planned)

- Phone connects over BLE and syncs time, date and weekday.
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

All pins below are ESP32 DevKit GPIO numbers. They match the sketch (`BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`) and the TFT_eSPI `User_Setup.h`.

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
   - For BLE later: the built-in ESP32 BLE library.
3. Open `BuddyBot/spookify_main/spookify_main.ino` (all modes in one sketch; the folder holds its `.h` files). The older single-purpose sketches (`home_screen_v1`, `song_testv1`, `mimikyu_buddy`) still work on their own.
4. Select the right port, then upload.

---

## Home screen v1

`BuddyBot/home_screen_v1/home_screen_v1.ino` draws the home screen on the 128x160 TFT:

- **Scenery by time of day.** The sky, sun/moon, stars, clouds, sea and grass change smoothly through dawn, morning, afternoon, evening, dusk, night and late night.
- **Clock** in a big 12-hour pixel font, with **room temperature** (DHT11) at the bottom-left. Humidity and date are not on this screen by design.
- **The mascot walks around the grass** and its mood follows the time of day:

| Time | Mood | What it does |
|------|------|--------------|
| 05:00-11:59 | sleepy | slow walk, long pauses, *zzz* when it stops |
| 12:00-16:59 | okish | normal walk, now and then a hop |
| 17:00-19:59 | okish | normal walk, now and then a hop |
| 20:00-23:59 | energetic | fast walk, lots of hops, sparkles |
| 00:00-04:59 | full sleepy | stays put and sleeps, *zzz* |

- **Touch:** tap = hop + heart. Hold for 1 s = jump to the next time of day (a demo shortcut).
- **Serial** (115200 baud): send `T0830` to set the time to 08:30.
- **Time source (v1):** there is no RTC or BLE sync yet. The clock starts at the time the sketch was **compiled**, then runs on `millis()`. Set `TIME_SCALE` to `60` at the top of the sketch to watch a whole day pass in 24 minutes.

![Home screen at different times of day](images/home_screen_v1_times_of_day_preview.png)

*The picture above is rendered on a PC by `tools/host_preview` (no hardware), not a photo of the device.*

To upload: open `BuddyBot/home_screen_v1/home_screen_v1.ino` in Arduino IDE (it needs `home_assets.h` next to it), with TFT_eSPI set up as in *Software setup*.
The older `BuddyBot/mimikyu_buddy` sketch (touch, shake and heat reactions) is separate and still works on its own.

---

## Home screen + BLE time sync (`home_ble_v1`)

A separate sketch (`BuddyBot/home_ble_v1/`) so the main sketch stays untouched. It is the v1 home screen plus Bluetooth: connect a phone and the clock shows the **real time**, with the **date and day** (`thu 24 dec`) above it. A small Bluetooth icon sits at the top right: blinking grey = waiting for a phone, blue = connected.

How to sync:
1. Flash `home_ble_v1`. The bot advertises as **Spookify**.
2. Open `tools/ble_time_sync.html` in Chrome on Android over https (for example by enabling GitHub Pages for this repo and opening `https://<user>.github.io/Spookify/tools/ble_time_sync.html`), tap *Connect and sync*, pick Spookify. iPhone Safari has no Web Bluetooth.
3. Or use the **nRF Connect** app: connect, open the service `5b8d0001-6e1a-4c3b-9f0e-7a1d2c3b4e5f`, write the characteristic `5b8d0002-6e1a-4c3b-9f0e-7a1d2c3b4e5f` as **text** with your local time as `YYYY-MM-DD HH:MM:SS` (e.g. `2026-12-24 14:10:05`).
4. Or on the serial monitor: `S2026-12-24 14:10:05`.

There is no RTC, so the time runs on the ESP32's own timer after the sync and is lost at power-off: sync again after each power-up (until then the clock starts at the compile time and no date is shown). If the upload says "Sketch too big", choose *Tools > Partition Scheme > Huge APP*. Not hardware-tested yet.

## Song test v1 (music screen)

`BuddyBot/song_testv1/song_testv1.ino` is a **separate test sketch** for the music screen, so it can be flashed on its own without touching the home screen. It is landscape (160x128, the TFT is mounted sideways; `TFT_ROTATION` is 1, use 3 if it shows upside-down).

There is no phone link yet, so a small built-in song plays (a beat clock, a lyrics timeline and a short buzzer melody). Everything on screen reacts to that beat:

- **Mimikyu with pink headphones** hops, squashes on the beat and sways side to side (bigger hop on the first beat of each bar). It breathes gently when paused. Music notes float up on the beat.
- **Equalizer:** 25 bars. The kick moves the low bars, the hi-hat the high ones; white peak caps fall slowly. Bars sink when paused.
- **Back / play-pause / next** buttons (they flash when pressed), a **progress bar** with elapsed and total time.
- **Lyrics:** previous line (dim), current line (the sung part turns pink, like karaoke), next line (dim). The lyrics are original placeholder text, two tracks (`neon bay`, `moon walk`).

| Control | Action |
|---------|--------|
| Touch: tap | play / pause |
| Touch: double tap | back (restart, or previous track if less than 3 s in) |
| Touch: hold 0.8 s | next track |
| Serial 115200: `n` / `p` / space / `m` | next / back / play-pause / mute the buzzer |

Pins: touch 33, buzzer 25 (the buzzer plays a little melody; set `USE_BUZZER` to 0 at the top of the sketch for silent). It needs `song_assets.h` next to it (generated by `tools/make_music_assets.py`, do not edit by hand) and TFT_eSPI set up as in *Software setup*; no other library.

![Music screen design](images/music_screen_preview_800x640.png)

*The picture is the design (rendered by `tools/make_music_assets.py`), not a photo. Checked on a PC with `tools/host_preview` (compile, beat sync, controls); **not yet run on the real hardware**: frame rate, colours, touch timing and buzzer are untested.*

---

## Repo layout

```
Spookify/
├── BuddyBot/
│   ├── spookify_main/
│   │   ├── spookify_main.ino    # ALL modes: tilt switching (MPU6050), touch, DHT11, APDS-9960 gestures, buzzer
│   │   ├── common.h             # pins, shared globals, buzzer sequencer, font, toast
│   │   ├── home_mode.h  music_mode.h  focus_mode.h  buddy_mode.h   # one namespace per mode
│   │   └── *_assets.h           # generated art (home/song are copies, focus/buddy are new); do not edit by hand
│   ├── home_ble_v1/
│   │   ├── home_ble_v1.ino      # home screen + BLE time/date sync (separate test sketch)
│   │   └── home_assets.h        # same art as home_screen_v1
│   ├── song_testv1/
│   │   ├── song_testv1.ino      # music screen test: beat-synced mascot, equalizer, lyrics, controls
│   │   └── song_assets.h        # generated art (background + mascot with headphones); do not edit by hand
│   ├── home_screen_v1/
│   │   ├── home_screen_v1.ino    # home screen: clock, temp, scenery, walking mascot
│   │   └── home_assets.h         # generated art (land, clouds, mascot); do not edit by hand
│   └── mimikyu_buddy/
│       ├── mimikyu_buddy.ino     # earlier sketch: touch, IMU, DHT, buzzer reactions
│       ├── SpriteAnimator.h      # Mimikyu moods, animations, particles, sounds
│       └── mimikyu_sprites.h     # sprite data
├── kicad/                        # PCB: KiCad project, libraries, print PDFs, renders (see kicad/README.md)
├── images/                       # screen design references and mascot art (see below)
├── tools/
│   ├── make_home_assets.py       # builds home_assets.h from a background picture + the mascot PNG
│   ├── make_music_assets.py      # draws the music screen design PNG and builds song_assets.h
│   ├── make_focus_screen.py      # draws the Focus Mode design PNG (python3 tools/make_focus_screen.py out.png 7 17 am); `--header` builds focus_assets.h
│   ├── ble_time_sync.html        # phone page (Web Bluetooth) that sends the phone's time to home_ble_v1
│   ├── make_buddy_assets.py      # builds buddy_assets.h (77x96 mascot, indexed)
│   └── host_preview/             # compile + render the sketches on a PC, no hardware (`driver_main` = spookify_main)
├── TFT_eSPI.zip                  # display library
├── LICENSE
└── README.md
```

### Images

| File | What it is |
|------|-----------|
| `images/home_screen_128x160.png` | Home screen design (clock, temperature, mascot on grass). Exact TFT size, the design that home screen v1 follows |
| `images/home_screen_preview_640x800.png` | Same design at 5x so it's easy to look at |
| `images/home_screen_v1_times_of_day_preview.png` | PC render of the v1 firmware at six times of day |
| `images/music_screen_160x128.png` | Music screen design (landscape, exact TFT size): neon city, Mimikyu with pink headphones, controls, progress, lyrics, equalizer. The design `song_testv1` follows |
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
- [x] Song test v1: music screen with beat-synced mascot, equalizer, lyrics, touch controls (written, needs a hardware test)
- [ ] Real now-playing data over BLE for the music screen (track, lyrics, progress) instead of the built-in song
- [x] `spookify_main`: tilt-to-switch (four-pose calibration) Clock / Music / Focus(+Stopwatch) / Buddy, humidity, touch per mode, APDS-9960 swipes on fake songs, talking Desk Buddy (written, PC-simulated, **needs a hardware test**)
- [ ] Date/day on the home screen
- [x] BLE time + date sync (`home_ble_v1`, separate sketch; PC-simulated only, needs a hardware test)
- [ ] Fold BLE time sync into `spookify_main`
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
See `wokwi/README.md`: circuit diagram + firmware simulation (ILI9341 stands in for the ST7735, DHT11 simulated as DHT22, touch as a push button). Untested until built once in VS Code.
