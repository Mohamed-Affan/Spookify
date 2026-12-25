# ChatGPT Work Log

Repository: `Mohamed-Affan/Spookify`
Working branch: `chatgpt`
GitHub account used: `ratishm1139-stack`

## Non-negotiable Git rule

- All reads and writes for this task target the `chatgpt` branch.
- Never commit, push, or otherwise write to `main`.
- Keep this file updated after each meaningful investigation or code change.

## Current task

Correct the MPU6050 orientation detection so the physical upright pose reliably selects Clock/Home mode, then verify the other tilt directions without disturbing unrelated modes.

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

## Current diagnosis

The likely issue is a mismatch between the physical MPU6050 board orientation and the firmware's assumed X/Y axes/signs. It would be unsafe to guess the correction from the blurry board photo. We need the actual accelerometer readings with the assembled device held still in the user's defined upright position before choosing the axis mapping.

## Hardware evidence requested (no firmware change yet)

1. Upload the current `BuddyBot/spookify_main/spookify_main.ino` sketch to the ESP32.
2. Open Serial Monitor at **115200 baud**, line ending **Newline**.
3. Send `o` once to enable IMU diagnostics.
4. Hold the device exactly in the upright position shown in the user's photo, without moving it, for 3-5 seconds.
5. Copy the repeated `imu x=...` lines here. Also report whether the device currently identifies the pose as `up`, `none`, or another pose.
6. Then, if possible, provide readings with the device tilted onto its right side and left side. Do not change the wiring or rotate the sensor board independently.

## Next steps after receiving readings

- Infer the actual gravity axis and sign from the stable upright sample.
- Determine whether the correction is a simple X/Y swap/sign inversion or whether a more general orientation mapping is needed.
- Make the smallest justified firmware change on `chatgpt` only.
- Add/update a repeatable calibration/diagnostic procedure if needed.
- Update README and CLAUDE.md only if user-facing controls, setup, or firmware behaviour changes.
- Run the repository's host-preview build/tests where applicable. Hardware orientation still requires confirmation on the real device.
- Record every meaningful change and test result in this file.

## Change log

- 2026-12-26: Created this work log on branch `chatgpt` after reviewing the firmware and project documentation. No firmware files changed. No writes were made to `main`. Waiting for stable upright MPU6050 serial readings before selecting axis corrections.
