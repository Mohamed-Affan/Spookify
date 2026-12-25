# ChatGPT Work Log

Repository: `Mohamed-Affan/Spookify`
Working branch: `chatgpt`
GitHub account used: `ratishm1139-stack`

## Non-negotiable Git rule

- All reads and writes for this task target the `chatgpt` branch.
- Never commit, push, or otherwise write to `main`.
- Keep this file updated after each meaningful investigation or code change.

## Current task

Apply the user's hardware-tested MPU6050-to-TFT mapping to the integrated Spookify firmware, preserving all unrelated modes and working only on `chatgpt`.

## Repository review completed

- Read `README.md`, `CLAUDE.md`, `BuddyBot/spookify_main/spookify_main.ino`, `BuddyBot/spookify_main/common.h`, and the legacy `BuddyBot/mimikyu_buddy/mimikyu_buddy.ino`.
- Reviewed the main mode headers: `home_mode.h`, `music_mode.h`, `focus_mode.h`, and `buddy_mode.h`.
- Reviewed the recursive repository tree on branch `chatgpt`.
- The active firmware is `BuddyBot/spookify_main/spookify_main.ino`; it reads MPU6050 accelerometer registers directly over I2C at address `0x68`, configured for +/-2 g (16384 LSB/g).
- The current pose logic assumes corrected sensor X is horizontal and corrected sensor Y points upward while the bot is upright:
  - `gAy > 0.65` and `abs(gAx) < 0.55` => upright / Clock.
  - `gAy < -0.65` => upside-down / Buddy.
  - `gAx < -0.65` => right side down / Music.
  - `gAx > 0.65` => left side down / Focus.
- Axis correction is currently limited to compile-time `IMU_SWAP_XY`, `IMU_INV_X`, `IMU_INV_Y` and live serial toggles `s`, `x`, `y`. There is no measured upright calibration or stored offset.
- The firmware already has serial diagnostics: send `o` to toggle a 500 ms stream of corrected, smoothed X/Y/Z readings and the detected pose. Send `h` for command help.
- The main sketch and MPU pose switching are explicitly documented as not yet hardware-tested.
- The uploaded photo shows the assembled breadboard and two sensor breakout boards, but the MPU6050 board's axis markings/orientation cannot be read reliably from this photo. A photo alone is insufficient to determine the correct X/Y swap and signs.

## Implementation completed (hardware validation pending)

- Replaced fixed X/Y axis assumptions in `spookify_main.ino` with a four-position measured gravity-vector calibration.
- Added commands: `C0` upright/Clock, `C1` right-side-down/Music, `C2` upside-down/Buddy, `C3` left-side-down/Focus.
- Each capture averages 60 raw accelerometer samples, checks the mean acceleration magnitude is within 0.75g..1.25g, normalizes the vector, and stores it in ESP32 Preferences/NVS.
- Measured orientation matching activates only when all four positions have been saved. Until then the original assumed X/Y mapping remains active.
- Added `o` diagnostics (smoothed normalized XYZ, magnitude, detected pose, calibration count) and `c` to clear saved calibration.
- Kept the 700 ms stable-pose debounce. Hardware test sketch confirmed: calibration pose C0/upright -> HOME/CLOCK rotation 0; C1/right -> MUSIC rotation 3; C2/down -> FOCUS rotation 2; C3/fourth tested side -> BUDDY rotation 1. Applied this mapping to integrated firmware by routing O_DOWN to M_FOCUS and O_LEFT to M_BUDDY, and setting Focus rotation to 2 while Buddy uses the left-side landscape rotation (default 1). Shake and face-down detection remain unchanged.
- Updated README and CLAUDE.md with the calibration procedure, verified mode mapping, and remaining integrated-firmware test status.
- Firmware commits: `8fc053d` (initial calibration implementation), `92c0858` (startup filter correction), `ea7a9b8` and `30fa5f4` (source formatting/syntax corrections after reviewing the fetched file). README commit: `189a79c`; CLAUDE.md commit: `6c4ae5a` (all on `chatgpt`).
- No changes were made to `main`.

## Latest mapping change (2026-12-26)

- Updated `BuddyBot/spookify_main/spookify_main.ino` on `chatgpt`: `modeFor(O_DOWN)` now selects `M_FOCUS`; `modeFor(O_LEFT)` now selects `M_BUDDY`. `rotationFor(M_FOCUS)` uses the landscape left rotation (default 1); Buddy uses portrait rotation 2. Upright and right-side Music mappings are unchanged.
- Commit: `4ac02bf` (firmware); README `b2ab7c4`; CLAUDE `91c82dd`.
- This is based on the user's separate TFT test results. The integrated main sketch has not yet been compiled/uploaded/tested after this mapping change.
- No writes to `main`.

## Validation status

- Source-level review completed for command parsing, sample capture, NVS persistence, vector matching, and mode mapping. Re-fetched the committed sketch and corrected escaped newline artifacts; confirmed the relevant C++ statements are separated correctly.
- No Arduino/ESP32 toolchain or hardware execution was performed in this session. Do not treat the firmware as hardware-verified yet.
- One robustness correction was made after review: the filtered gravity vector starts at zero rather than an assumed upright vector, avoiding a false startup bias.

## Hardware calibration procedure

1. Open `BuddyBot/spookify_main/spookify_main.ino` in Arduino IDE and upload to the ESP32.
2. Open Serial Monitor at **115200 baud**, line ending **Newline**.
3. Hold the complete device still in the upright position shown in the user's photo and send `C0`. Wait for the `Saved upright` message.
4. Hold the complete device with its right side down and send `C1`. Wait for confirmation.
5. Hold it upside-down and send `C2`. Wait for confirmation.
6. Hold it with its left side down and send `C3`. Wait for `Calibration complete`.
7. Send `o` to enable diagnostics. Check that the upright pose reports `up`; then test all four positions and confirm Clock/Music/Focus/Buddy switching with C0=Clock, C1=Music, C2=Focus, C3=Buddy.
8. Power-cycle and repeat the four positions to verify calibration persists.

Do not move the MPU breakout independently of the assembled bot during this process. If calibration must be repeated, send `c` then capture all four positions again.

## Next steps after receiving readings

- Infer the actual gravity axis and sign from the stable upright sample.
- Determine whether the correction is a simple X/Y swap/sign inversion or whether a more general orientation mapping is needed.
- Make the smallest justified firmware change on `chatgpt` only.
- Add/update a repeatable calibration/diagnostic procedure if needed.
- Update README and CLAUDE.md only if user-facing controls, setup, or firmware behaviour changes.
- Run the repository's host-preview build/tests where applicable. Hardware orientation still requires confirmation on the real device.
- Record every meaningful change and test result in this file.

## Change log

- 2026-12-26: Applied hardware-tested integrated mode mapping: C0 Clock/rotation 0, C1 Music/rotation 3, C2 Focus/rotation 2, C3 Buddy/rotation 1. Main firmware updated on `chatgpt`; README and CLAUDE updated. Main firmware still requires integrated upload/test. No writes to `main`.
- 2026-12-26: Implemented persistent four-pose MPU6050 gravity-vector calibration in `BuddyBot/spookify_main/spookify_main.ino`; updated README and CLAUDE.md. Source reviewed, but not compiled with Arduino toolchain or hardware-tested. All commits target `chatgpt`; no writes to `main`.
- 2026-12-26: Created this work log on branch `chatgpt` after reviewing the firmware and project documentation. No writes were made to `main`.
\n\n## Hardware display fixes (2026-12-26)\n- Clock portrait uses TFT rotation 2 because rotation 0 appeared upside down on the assembled display.\n- Focus remains landscape, matching the original `main` branch layout (`W=160`, `H=128`); it now uses the left-landscape rotation.\n- Buddy uses portrait layout (`W=128`, `H=160`) and rotation 2; C3/left calibration still selects Buddy.\n- Music melody output through the buzzer has been removed; buzzer is globally disabled with `USE_BUZZER 0`.\n- Hardware verification still required for all four orientations. Use Serial Monitor commands `M0`..`M3` to force each mode during testing.\n