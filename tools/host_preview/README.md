# Host preview (no hardware needed)

Compiles `BuddyBot/home_screen_v1/home_screen_v1.ino` on a PC against tiny fake `Arduino.h`, `TFT_eSPI.h` and `DHT.h`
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
