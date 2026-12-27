# Spookify — Project Problem Log

> **Living document:** Use this file to document problems currently facing the project. Add new dated sections as issues arise. Keep previous reports and record the evidence, steps tried, fixes, and verification status. Do not mark an issue resolved without evidence.

## Current issue: Music screen freeze and distorted mascot

## 1. Purpose

This report describes the current Music screen problem in the Spookify ESP32 project. Claude should inspect the actual source, reproduce the relevant failure paths, identify the root cause, and implement a focused fix.

**Important:** Treat the observations as evidence, not proof of a particular root cause. Do not assume the issue is caused by the MPU6050. The visible failure is in the Music screen.

## 2. Hardware and display setup

- ESP32 Dev Module
- 1.8-inch ST7735 TFT display
- MPU6050 accelerometer/gyroscope
- DHT11 sensor
- APDS-9960 gesture sensor
- TTP223 touch sensor
- Buzzer (currently disabled)

The TFT is used in landscape and portrait orientations. Music mode previously logged rotation value `3`.

Serial Monitor: `115200` baud, line ending `Newline`.

## 3. Expected behaviour

When Music mode is selected (normally through the right-side MPU6050 pose, mapped to `M1`), it should:

1. Enter Music mode and apply the correct display rotation.
2. Render the Music background and complete UI.
3. Display the mascot with correct proportions and colours.
4. Draw the visualizer bars, notes, controls, progress, and lyrics.
5. Continue refreshing smoothly without freezing or turning black.
6. Continue responding to supported touch and gesture inputs.
7. Remain stable when playback is paused or resumed.

## 4. Actual symptoms reported

- The Music screen appears, but then stops updating / appears frozen.
- The display may become black or stop showing expected changing content.
- The mascot image is visibly distorted.
- Serial debug output indicates that the Music frame routine reaches all temporary checkpoints M1–M9.
- APDS-9960 gesture messages continue appearing, with playback state messages such as `play` and `pause`.

The issue is not confirmed fixed. Do not mark it resolved without testing.

## 5. Serial Monitor evidence

Representative log:

```text
mode: music (rotation 3)
gesture: 4 ...
pause
M1: frame entered
M2: touch done
M3: updateBars done
M4: drawBars done
M5: drawMascot done
M6: drawNotes done
M7: drawControls done
M8: drawProgress done
M9: drawLyrics done
gesture: 3 ...
play
gesture: 3 ...
pause
```

The checkpoints mean:

- M1: frame function entered.
- M2: touch processing completed.
- M3: bar/visualizer update completed.
- M4: bars drawing completed.
- M5: mascot drawing completed.
- M6: notes drawing completed.
- M7: controls drawing completed.
- M8: progress drawing completed.
- M9: lyrics drawing completed.

**What this establishes:** the instrumented Music frame routine reached its final checkpoint for at least the logged frame(s).

**What it does not establish:** that the framebuffer was successfully pushed to the physical TFT, that every later loop iteration completed, that the display driver remained healthy, or that the screen refresh was visually correct. These checkpoints do not prove the root cause.

## 6. Files and code paths to inspect

Inspect the current repository contents before editing. Expected relevant files:

- `BuddyBot/spookify_main/spookify_main.ino`
- `BuddyBot/spookify_main/music_mode.h`
- `BuddyBot/spookify_main/song_assets.h`
- `BuddyBot/spookify_main/common.h`
- Any included display/framebuffer setup or shared drawing utilities.

The main loop was previously observed to call functions in roughly this order:

```cpp
serialPoll();
imuPoll(now);
dhtPoll(now);
apdsPoll(now);
// other mode/task updates
// active mode frame
drawToast();
fb.pushSprite(...);
```

Verify the current source; do not assume this order is unchanged. Trace the complete path from mode selection through Music rendering to the actual TFT push. Inspect framebuffer creation, dimensions, rotation, clearing, lifecycle, and transfer.

## 7. Mascot asset rendering and possible PROGMEM issue

Previously inspected declarations in `song_assets.h`:

```cpp
constexpr int SONG_MIMI_W = 47, SONG_MIMI_H = 52;
constexpr int SONG_MIMI_X = 108, SONG_MIMI_Y = 56;

const uint16_t SONG_MIMI_PAL[9] PROGMEM = {
    // palette entries
};

const uint8_t SONG_MIMI_IDX[2444] PROGMEM = {
    // indexed image data
};
```

The earlier renderer directly indexed these arrays:

```cpp
uint8_t ix = SONG_MIMI_IDX[sy * SONG_MIMI_W + sx];
if (ix) fb.drawPixel(x0 + dx, y0 + dy, SONG_MIMI_PAL[ix]);
```

This is a **potential issue to investigate**, not a confirmed root cause. Verify the exact declarations and correct access method for the ESP32 Arduino toolchain. If required, use appropriate `pgm_read_byte()` / `pgm_read_word()` accessors or another ESP32-safe method.

If changing `drawMascot()`:

- Ensure `sx` and `sy` remain within source image bounds.
- Validate palette indices before reading the palette.
- Ensure destination coordinates remain within framebuffer bounds.
- Check scaling arithmetic and invalid/zero dimensions.
- Preserve transparency (index 0 was previously treated as transparent).
- Avoid excessive per-pixel work that harms frame rate.
- Check whether rotation or framebuffer dimensions cause stretching or misplaced output.

Do not assume that changing PROGMEM reads alone will solve the freeze.

## 8. Display refresh / framebuffer investigation

The fact that M9 prints does not prove that the display was updated. Investigate:

1. Whether `fb.pushSprite()` or the current equivalent is called after the Music frame.
2. Whether the sprite/framebuffer pointer is valid and not unexpectedly deleted or recreated.
3. Whether sprite dimensions match the active display orientation.
4. Whether display rotation and sprite dimensions remain consistent.
5. Whether drawing functions write outside framebuffer bounds.
6. Whether blocking code or locks prevent the main loop from progressing.
7. Whether the display update is skipped by a condition.
8. Whether the framebuffer is cleared at the correct time.
9. Whether the display driver is reinitialised or rotation changed repeatedly.
10. Whether frame rate or full-screen transfer size is too high.

Add targeted diagnostics around the actual display push and loop iteration. Avoid excessive Serial logging that changes timing.

## 9. Gesture and playback-state investigation

The log showed repeated APDS gesture messages and playback-state changes, e.g.:

```text
gesture: 3
play
gesture: 3
pause
```

This confirms gesture events were being received; it does **not** prove gestures cause the visual freeze.

Inspect:

- APDS polling frequency and interval enforcement.
- Whether one physical gesture generates multiple events.
- Gesture debounce / neutral-state handling.
- Whether `music::gesture()` repeatedly changes playback state.
- Whether gesture handling blocks or performs drawing.
- Whether play/pause transitions clear or reset the framebuffer or interrupt frame updates.

As a reversible diagnostic, temporarily disable only the APDS gesture polling/callback path and test whether the visual freeze remains. Do not permanently remove gesture functionality unless evidence supports that fix.

## 10. Other root-cause candidates to investigate

These are investigation areas, not conclusions:

### A. Out-of-bounds memory access
- Asset index exceeds declared image data.
- Palette index is invalid.
- Drawing coordinates exceed framebuffer dimensions.
- Declared dimensions and array lengths do not match.

### B. Asset memory access
- PROGMEM arrays use an unsuitable access method.
- Asset data types or palette format do not match drawing APIs.

### C. Framebuffer / rotation mismatch
- Sprite created for one rotation and displayed using another.
- Rotation changes after sprite creation.
- Drawing coordinates assume different dimensions from the active framebuffer.

### D. Display transfer / refresh
- Sprite push is skipped or not reached.
- Full-screen pushes are too slow.
- SPI/display configuration is incorrect.
- Another task or sensor routine interferes with updates.

### E. Gesture repetition
- Repeated gestures toggle play/pause quickly.
- Gesture processing takes too long or resets UI state.

### F. Blocking / timing
- Delays, waits, loops, or sensor reads block the main loop.
- A function waits indefinitely.
- Serial logging is excessive.

### G. State management
- Music mode is repeatedly re-entered.
- Frame state is reset every loop.
- Playback/animation timers are incorrect.
- Another mode or input handler unexpectedly modifies shared state.

## 11. Required debugging approach

1. Read current source and identify the active Music rendering path.
2. Map the complete call flow from mode selection to frame rendering and TFT push.
3. Check current Git branch and working-tree changes before editing.
4. Preserve unrelated user changes; never overwrite or discard local modifications.
5. Verify framebuffer dimensions, rotation, sprite lifecycle, and push behaviour.
6. Audit mascot declarations, index calculations, palette reads, and destination coordinates.
7. Audit gesture polling and playback-state transitions.
8. Add minimal, targeted diagnostics where needed.
9. Make one logically grouped fix at a time.
10. Explain the root cause and why the patch addresses it.
11. Compile if the build environment is available.
12. Give exact hardware test steps and distinguish compilation from physical verification.

Do not make many speculative changes at once. Keep changes small enough to test.

## 12. Acceptance criteria

- [ ] Music mode opens reliably.
- [ ] Correct rotation and framebuffer dimensions are used.
- [ ] Mascot has correct proportions and colours.
- [ ] Mascot rendering does not access invalid memory.
- [ ] Bars, notes, controls, progress, and lyrics render correctly.
- [ ] Screen continues refreshing instead of freezing or turning black.
- [ ] Music mode remains stable for several minutes.
- [ ] Gesture input does not cause repeated unintended play/pause toggles.
- [ ] Touch controls still work.
- [ ] Switching away from and back to Music mode works.
- [ ] Other modes remain unaffected.
- [ ] No buzzer behaviour is reintroduced.
- [ ] No unrelated UI, asset, or mode behaviour is changed.
- [ ] Build result is reported accurately.
- [ ] Hardware tests are reported separately from software/compile checks.

## 13. Scope restrictions

Keep the task focused on the Music screen issue. Do not modify these unless the root-cause investigation proves a direct dependency:

- MPU6050 calibration and pose classification
- Mode-to-pose mapping
- Home/Clock screen design
- Focus mode or Buddy mode
- DHT11 logic
- APDS-9960 functionality beyond targeted diagnosis or necessary fix
- Touch functionality beyond necessary fix
- Buzzer configuration (currently disabled)
- Song artwork or lyrics content

Do not redesign the Music screen. Preserve its intended appearance and functionality.

## 14. Git safety instructions

The user has explicitly instructed that the `main` branch must not be modified or pushed to.

- Check current branch and `git status`.
- Preserve uncommitted changes.
- Work on `chatgpt` unless the user explicitly gives a new instruction.
- Never commit to or push to `main`.
- Do not switch branches in a way that discards existing work.
- Show changed files and a concise diff/summary.
- Do not push anything unless the user explicitly asks.

## 15. Final report Claude must provide

1. **Root cause:** What specifically caused the freeze/black screen and mascot distortion? If unproven, state what remains uncertain.
2. **Evidence:** Which source findings or tests support the diagnosis?
3. **Files changed:** List every changed file and reason.
4. **Fix summary:** Explain the implementation in plain language.
5. **Build result:** State whether compilation succeeded, failed, or was unavailable.
6. **Hardware test plan:** Give exact ESP32/TFT test steps.
7. **Known limitations:** Mention anything not verified.
8. **Git status:** State the branch and whether anything was committed or pushed.

**Do not claim the issue is fixed just because the code compiles. The actual screen refresh and mascot rendering must be checked on hardware.**

---

## Future problem entries

Add new problems below this line. For each issue, record the date, affected feature, observed symptoms, exact logs, reproduction steps, investigation, changes attempted, and verification status. Keep earlier problem entries intact.
