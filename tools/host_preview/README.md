# Host preview (no hardware needed)

Compiles `BuddyBot/home_screen_v1/home_screen_v1.ino` (and, with `driver_song.cpp`, `BuddyBot/song_testv1/song_testv1.ino`) on a PC against tiny fake `Arduino.h`, `TFT_eSPI.h` and `DHT.h`
and dumps the frames the TFT would show. Use it to check layout, colours and animation, and to catch compile errors.
It does NOT test SPI speed, the DHT11, the touch pad or real frame rate.

```
cd tools/host_preview
g++ -std=c++17 -Wall -Wextra -O1 -I. -o driver driver.cpp
mkdir -p out && cd out
../driver frames     # 8 times of day  -> frame_*.raw
../driver day        # whole day, one frame per 40 min -> day_*.raw
../driver touch      # hold (next period) then tap (hop + heart) -> tap.raw
../driver spark      # prints how many night frames contain sparkles
python3 ../render.py .   # .raw -> .png + sheet.png
```
Mock limits: `pushImage`/`pushSprite` are plain copies, `millis()` is a fake counter advanced 1 ms per loop,
the serial port is fed from the scenario. If the sketch starts using a new TFT_eSPI/Arduino call, add it to the mock first.

## Song test v1 (landscape 160x128)
```
g++ -std=c++17 -Wall -Wextra -O1 -I. -o driver_song driver_song.cpp
mkdir -p out_song && cd out_song
../driver_song beat      # 8 frames across one beat -> beat_*.raw
../driver_song lyrics    # 6 moments of track 1 -> lyrics_*.raw
../driver_song controls  # tap = pause, tap = play, double tap = back, hold = next, serial n/p
../driver_song bars      # prints bar height min/max (should move, stay inside 1..19)
python3 ../render.py . --landscape
```
The mock `ledcWriteTone` just stores the last frequency in `g_tone`; the buzzer sound itself is not tested.

## spookify_main (all modes)
```
g++ -std=c++17 -Wall -Wextra -O1 -I. -o driver_main driver_main.cpp
mkdir -p out_main && cd out_main
../driver_main modes    # nominal-axis poses -> clock / music / buddy / focus, rotations + sizes, flat on desk, wobble
../driver_main nompu    # MPU6050 missing, forced buddy mode
../driver_main buddy    # tap, spam, pet, shake, hot, cool, sleepy, asleep, face-down
../driver_main focus    # start/pause/reset, stopwatch, timer ending while on another mode
../driver_main music    # APDS gestures + tap
../driver_main home     # humidity + tap
python3 ../render_main.py .   # .raw -> 3x .png (frame size is in the file name)
```
Extra mocks: `Wire.h` (MPU6050, driven by `g_ax/g_ay/g_az`, values must stay inside +-2 g or they wrap), `Adafruit_APDS9960.h` (`g_apds_gesture`).
Let the first pose settle (`run(2000)`) before forcing a mode, otherwise the first stable pose switches it back.

## home_ble_v1 (BLE time sync)
```
g++ -std=c++17 -Wall -Wextra -O1 -I. -o driver_ble driver_ble.cpp
mkdir -p out_ble && cd out_ble
../driver_ble sync       # before / connected / synced / +65 s / disconnected -> s*.raw (128x160 RGB565)
../driver_ble calendar   # weekday + leap-year checks, invalid dates ignored, 7-byte format, serial S command
```
`BLEDevice.h` is a tiny mock: `g_ble_server.svc.ch.mockWrite("...")` is a phone write, `g_ble_server.mockConnect()/mockDisconnect()`. The real BLE library is not exercised.

MPU6050 scenarios (self-checking: they print `[PASS]`/`[FAIL]` lines and exit 1 on a failure):
```
../driver_main mpu_init       # register setup, scale, WHO_AM_I rejection
../driver_main mpu_cal 1      # C0..C3 with the sensor mounted rotated / on the back (mount 1 or 2), then all poses
../driver_main mpu_boot 1     # run right after mpu_cal with the same mount: values must load from "flash" (prefs_mock.txt)
../driver_main mpu_calfail    # moving, 1.7 g, duplicate pose, replaced C command, CX, no sensor, bad commands
../driver_main mpu_noise      # heavy noise, carrying/swinging, slow quarter turn, 180 degree turn: no false switches
../driver_main mpu_hyst       # hovering around 45 degrees, hysteresis
../driver_main mpu_recover    # cable pulled, chip power-cycled, failed reads
../driver_main mpu_legacy     # old chatgpt-branch NVS blob imported, c / CX wipe it, bad magic ignored
../driver_main serial_cmds    # every older serial command still works
```
