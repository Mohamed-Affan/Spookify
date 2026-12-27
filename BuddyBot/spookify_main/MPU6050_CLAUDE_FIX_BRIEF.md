# Claude Task Brief: Fix MPU6050 Pose Detection and Mode Switching in Spookify

## Objective

Review and fix only the MPU6050 pose detection, calibration, orientation classification, and mode-switching logic in the Spookify ESP32 project.

The goal is to make all four physical device poses reliably select the intended screen, without accidental switching, unstable detection, or incorrect pose mapping.

## Hardware

- ESP32 Dev Module
- MPU6050 accelerometer/gyroscope module
- TFT display and other peripherals (outside this task's scope)

## Required four-pose mapping

| Calibration command | Physical pose | Expected orientation | Expected mode |
|---|---|---|---|
| `C0` | Device upright | `O_UP` | Clock / Home (`M0`) |
| `C1` | Device resting on its right side | `O_RIGHT` | Music (`M1`) |
| `C2` | Device upside down | `O_DOWN` | Focus (`M2`) |
| `C3` | Device resting on its left side | `O_LEFT` | Buddy (`M3`) |

Serial commands:
- `C0`, `C1`, `C2`, `C3`: capture the corresponding calibration pose.
- `c`: clear saved calibration and restore default mapping.
- `o`: toggle MPU debug output.
- `M0` through `M3`: force a screen mode manually for testing.

Do not silently change the meaning of these commands.

## Existing implementation to inspect

Main file:

`BuddyBot/spookify_main/spookify_main.ino`

Relevant existing functions and structures include:

- `ImuVec`, `ImuCalibration`, `IMU_DEFAULT_POSES`
- `loadImuCalibration()`, `saveImuCalibration()`
- `captureImuPose(uint8_t index)`, `resetImuCalibration()`
- `normalized()`, `vecDot()`, `classifyPose()`
- `imuPoll(uint32_t now)`, `modeFor(Orient o)`, `startMode(Mode m, uint32_t now)`

The current firmware stores calibration in ESP32 `Preferences` / NVS using namespace `spookify` and key `imuCal`. It uses a calibration magic value and a four-bit mask. Preserve valid saved calibration and backward compatibility unless a migration is necessary and documented.

The current accelerometer read starts at register `0x3B`, requests six bytes, and scales readings by `16384.0f` for the ±2g range. Verify sensor configuration before changing this assumption.

## Required engineering work

### 1. Audit sensor setup

- Verify MPU6050 I2C address, wiring assumptions, `Wire.begin()` configuration, wake-up/configuration, and accelerometer full-scale range.
- Confirm the conversion factor matches the configured range.
- Check I2C read failure handling.
- Do not add a new sensor library without a clear technical reason.

### 2. Improve calibration reliability

- Capture enough samples while the device is stationary.
- Reject calibration when acceleration magnitude is outside a sensible range or readings are unstable.
- Consider sample variance/spread, not only average magnitude.
- Normalize each stored pose vector.
- Never overwrite a valid saved pose after a failed or unstable capture.
- Print clear requested-pose, measured-vector, stability, and save-status messages.
- Keep calibration mask and NVS persistence correct.
- Do not claim 4/4 calibration unless all four valid poses are stored.
- Detect duplicate or nearly identical calibration vectors and warn/reject them.

### 3. Improve orientation classification

- Compare the live normalized gravity vector with all four stored pose vectors.
- Use a confidence threshold and a margin between the best and second-best match.
- Return `O_NONE` between poses or when readings are unstable.
- Avoid switching while the device is moving or shaking.
- Verify right-side and left-side mappings are not swapped.

### 4. Improve filtering and switching stability

- Use an appropriate low-pass filter.
- Avoid excessive filtering lag.
- Require a candidate pose to remain stable for a configurable dwell period before switching.
- Add hysteresis to prevent rapid switching near thresholds.
- Reset candidate timing correctly when the candidate changes or becomes `O_NONE`.
- Do not switch modes due to transient acceleration.

### 5. Add useful serial diagnostics

When `o` debug mode is enabled, print at a reasonable interval:

- Raw or filtered accelerometer values
- Normalized gravity vector
- Acceleration magnitude
- Candidate pose
- Best pose score and confidence margin, if available
- Stable orientation
- Current mode
- Calibration mask

Avoid printing on every loop iteration.

### 6. Verify mode mapping and rotations

The mapping must remain:

```cpp
O_UP    -> M_HOME
O_RIGHT -> M_MUSIC
O_DOWN  -> M_FOCUS
O_LEFT  -> M_BUDDY
```

Check that `rotationFor()` remains consistent with existing screen layouts. Do not redesign TFT layouts or rendering as part of this task.

## Scope restrictions

- Fix MPU6050 calibration and pose detection only.
- Do not redesign Music, Clock, Focus, or Buddy rendering.
- Do not change mascot assets, music animation, lyrics, equalizer, touch controls, buzzer behavior, or TFT drawing functions.
- Do not change the intended four-pose mapping.
- Do not remove existing serial commands.
- Do not erase NVS calibration automatically at startup.
- Never claim hardware validation unless firmware has actually been flashed and tested on the physical device.

## Required test plan

1. Boot with saved calibration and verify the reported calibration count.
2. Enable debug with `o`.
3. Hold upright: verify `O_UP` / Clock.
4. Hold on right side: verify `O_RIGHT` / Music.
5. Hold upside down: verify `O_DOWN` / Focus.
6. Hold on left side: verify `O_LEFT` / Buddy.
7. Rotate slowly and check for rapid false switching.
8. Shake/move the device and verify transient acceleration does not trigger switching.
9. Run `C0` through `C3` and verify stable calibration saves.
10. Restart and verify all four calibration poses load from NVS.
11. Test `c` only as a deliberate reset, then verify default mapping and recalibration.

## Deliverables from Claude

Before editing:
1. Explain the current MPU6050 implementation and concrete weaknesses.
2. Propose a minimal MPU-only change plan.

After editing:
1. List every file changed and why.
2. Provide the updated MPU-related functions.
3. Explain calibration and classification thresholds.
4. Provide sample serial output for successful calibration and pose detection.
5. Provide a hardware test checklist.
6. State which tests were run and which require physical ESP32 testing.

Keep changes minimal, readable, and safe. Preserve unrelated project functionality.
