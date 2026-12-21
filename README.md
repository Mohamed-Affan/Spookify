# Spookify 👻

A pocket-sized **ESP32 desk bot** with a Mimikyu mascot. It's a desk clock, a stopwatch, a room weather station, a BLE music remote and a tiny virtual pet, all on one 1.8" screen. Rotate it to switch modes, wave your hand to control music, and tap or pet the Mimikyu to play with it.

> Fan project. Mimikyu is a Pokémon character owned by Nintendo / Creatures Inc. / GAME FREAK inc. This project is non-commercial and not affiliated with them.

---

## Features

| # | Feature | Status |
|---|---------|--------|
| 1 | **Clock + room temperature** (DHT11) with time-of-day scenery | 🟡 Home screen v1 works on the real device (user-tested); clock is not synced yet, humidity not shown |
| 2 | **Rotate to change mode**: Clock → Stopwatch → Desk Buddy → Clock (MPU6050) | 🟡 IMU read done, mode switching planned |
| 3 | **BLE phone link**: time, date, day, now-playing song, WhatsApp notification pop-ups | 🔲 Planned |
| 4 | **Gesture music control**: next, previous, play/pause (APDS-9960) | 🔲 Planned (the music screen exists as `song_testv1`, touch-controlled for now) |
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

## Software setup

1. Install the **ESP32 board package** in Arduino IDE (board: *ESP32 Dev Module*).
2. Install libraries:
   - **TFT_eSPI**: a copy is included as `TFT_eSPI.zip` in this repo. Edit its `User_Setup.h` for your 1.8" ST7735 and wiring.
   - **DHT sensor library** (Adafruit), plus *Adafruit Unified Sensor*.
   - For the planned features: an APDS-9960 library (e.g. SparkFun or Adafruit) and the built-in ESP32 BLE library.
3. Open `BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`. The folder must also contain `SpriteAnimator.h` and `mimikyu_sprites.h`.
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
├── images/                       # screen design references and mascot art (see below)
├── tools/
│   ├── make_home_assets.py       # builds home_assets.h from a background picture + the mascot PNG
│   ├── make_music_assets.py      # draws the music screen design PNG and builds song_assets.h
│   ├── make_focus_screen.py      # draws the Focus Mode design PNG (python3 tools/make_focus_screen.py out.png 7 17 am)
│   └── host_preview/             # compile + render the home screen / song test on a PC, no hardware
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
| `images/focus_screen_160x128.png` | Focus Mode screen design (landscape, exact TFT size): an orange digital clock filling the whole screen: hour panel, minutes panel, am/pm labels with an indicator dot (as in the user's sketch). Design only, no firmware yet |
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
- [ ] Humidity on the home screen, date/day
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
