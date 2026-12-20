# Notes for AI assistants (read this first)

This file is the handoff log for AI tools (Claude Code etc.) working on **Spookify**, an ESP32 Mimikyu desk bot. Humans should read `README.md`.

## Rules for any AI working here

1. Read this file before changing anything.
2. **After every piece of work, update this file**: tick/add items in "Status", add a line to "Change log" (newest first), and note anything the next person must know.
3. If you change pins, features or setup, update `README.md` in the same commit. Keep the README pin table and the sketch's pin constants in sync.
4. Don't claim a feature is done unless the code for it exists in the repo. Mark untested hardware behaviour as untested.
5. Keep the user's preference: short, direct, informal explanations.

## Project summary

ESP32 Dev Module + 1.8" 8-pin ST7735 TFT + MPU6050 + DHT11 + APDS-9960 + TTP223 touch + buzzer. Mascot: Mimikyu.
Planned modes: Clock/temp/humidity -> Stopwatch -> Desk Buddy (rotate the bot to cycle). BLE phone link (time, now-playing, WhatsApp notifications), APDS-9960 gesture music control, Rock-Paper-Scissors stretch goal.

## Pin configuration (source of truth: user's wiring)

| Part | Pin | ESP32 GPIO |
|------|-----|-----------|
| TFT CS | CS | 5 |
| TFT RST | RESET | 14 |
| TFT DC | A0/DC | 27 |
| TFT MOSI | SDA/MOSI | 23 |
| TFT SCK | SCK/SCL | 18 |
| TFT VCC, LED/BLK | | 3.3V |
| APDS-9960 + MPU6050 | SDA / SCL | 21 / 22 (shared I2C; 0x39 and 0x68) |
| DHT11 | DATA | 26 |
| TTP223 touch | OUT | 33 |
| Buzzer | + | 25 (- to GND) |

GPIO 27 is TFT DC, so nothing else may use it. TFT MISO is unused (`-1`).

## Repo map

- `BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`: main sketch. Reads touch (tap < 0.6 s, hold = petting), MPU6050 (shake, face-down), DHT11 (overheat at >= 32 C, clears <= 30 C), non-blocking buzzer sequences. Drives the `SpriteAnimator`.
- `BuddyBot/mimikyu_buddy/SpriteAnimator.h`: Mimikyu moods (Idle, Happy, Purr, Dizzy, Hot, Alarm, Sleep, Vibe), particles, sound callbacks.
- `BuddyBot/mimikyu_buddy/mimikyu_sprites.h`: sprite data.
- `images/`: design references and art (not used by firmware yet):
  - `home_screen_128x160.png` (+ `home_screen_preview_640x800.png`, 5x): target home screen. Layout: big pixel-font "8:30" clock at y~37-72, `27C` temperature with thermometer icon bottom-left, mascot bottom-right standing on a gradient grass field, sky/clouds/sea background. Time and temperature are placeholders. Date/day and humidity were deliberately removed from this design.
  - `mascot_77x96_transparent.png`: the Mimikyu sprite, RGBA, 6 colors + transparent, real pixel size. Use this for firmware. `mascot_4x_308x384_transparent.png` is 4x for viewing; `mascot_transparency_preview.png` is only a checkerboard preview.
- `TFT_eSPI.zip`: copy of the display library; `User_Setup.h` must be configured (snippet in README).
- `README.md`: human-facing docs.

## Status

Done:
- [x] Mimikyu sprite animation with moods and sounds
- [x] Touch tap / hold-to-pet handling
- [x] MPU6050 shake and face-down detection (raw I2C, +-2 g)
- [x] DHT11 read with overheat hysteresis (drives the Hot mood only; not shown on screen yet)
- [x] Non-blocking buzzer
- [x] README with features, wiring, setup
- [x] Sketch pins aligned with real wiring (touch 33, DHT 26)
- [x] Home screen design image (128x160) and transparent mascot PNGs added in `images/` (design only, not implemented in code)

Not done:
- [ ] Clock / temperature screen in firmware, following `images/home_screen_128x160.png` (convert the PNGs to RGB565 arrays; humidity and date are not in the design yet)
- [ ] Rotation-based mode switching (Clock -> Stopwatch -> Buddy -> Clock); MPU6050 is read but only for shake / face-down so far
- [ ] Stopwatch
- [ ] BLE: time/date/day sync, now-playing, WhatsApp notification pop-ups
- [ ] APDS-9960 gestures for next / previous / play-pause (no APDS code in the repo yet)
- [ ] Rock-Paper-Scissors
- [ ] Verify on hardware that the updated pins work (the pin change was made from the user's wiring table, not tested here)
- [ ] 3D-printed enclosure

## Change log (newest first)

- 2026-12-20: Added `images/` folder: home screen design (128x160 + 5x preview) and the mascot sprite as transparent PNGs (77x96, 4x, checkerboard preview). Documented in README and here. No firmware changes.
- 2026-12-19: Updated sketch pins to the real wiring (touch 27 -> 33 because GPIO 27 is TFT DC; DHT11 4 -> 26). Added full pin tables and `User_Setup.h` snippet to README. Created this file.
- 2026-12-19: Wrote the project README (features, modes, hardware, setup, roadmap).
- 2026-12-19: Initial repo (`v0`): BuddyBot sketch, sprites, TFT_eSPI zip.

## Gotchas

- Mascot art credit: the source sprite had an artist signature ("a9k") in its corner, which was removed from `images/`. If the art isn't the user's own, credit the artist in the README.
- The mascot PNG is 77x96, about 60% of the 128 px screen width. A smaller on-screen version needs hand-cleaning, since plain downscaling loses the face details.
- Sketches (time-of-day mood: morning sleepy, afternoon/evening okish, night energetic, late night sleepy; music player screen with bar visualizer; Focus Mode big timer) exist only as the user's paper drawings, not in the repo.
- The repo URL is `https://github.com/Mohamed-Affan/Spookify` (GitHub redirects the lowercase name).
- The sketch supports both ESP32 Arduino core 2.x and 3.x (`ledcAttach` vs `ledcSetup`).
- MPU6050 face-down detection assumes `az < -0.8`; flip the sign if the board is mounted differently.
