# Heartbeat Sensor: notes for Claude

Handheld 24 GHz radar "motion tracker". It shows people in front of it as fading blips on a
sonar-style screen. It runs on an ESP32-C5 (Arduino framework via PlatformIO).
See README.md for the hardware and the user-facing controls.

## Build, flash, monitor
- PlatformIO lives in a short core dir. Always set `PLATFORMIO_CORE_DIR=C:\pio` and call
  `C:\pio\penv\Scripts\pio.exe` (`pio` is not on PATH).
- **Always pass `-e esp32-c5-waveshare` when uploading.** A bare `pio run -t upload` flashes
  both envs, and `lcd-diag` goes on last, so the board ends up running the diagnostic.
  ```powershell
  $env:PLATFORMIO_CORE_DIR='C:\pio'; & C:\pio\penv\Scripts\pio.exe run -e esp32-c5-waveshare -t upload --upload-port COM9
  ```
- The board is on **COM9** (CH343, the "UART" USB-C port). Serial runs at 115200. A healthy boot prints
  `[hbs] ready, free heap ...` and then `[hbs] ~30 fps | radar frames N ...` every 2 s.
- The platform is pinned to pioarduino **55.03.313** (Arduino 3.3.13 / IDF 5.5.6) on purpose.
  Don't bump it to "stable": that pulls Arduino 4 / IDF 6.

## Host-side checks (no board needed)
`scene.cpp` and `renderer.cpp` are platform independent, so they build with plain g++ on Windows:
- Radar replay (filter regression test):
  `g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/replay.cpp src/scene.cpp -o replay.exe`
  then `replay.exe tools/radar_replay/empty_room_log.txt`.
  Baseline at MED sensitivity: **contact shown in 376/508 frames (74%)**. Any filter change must
  keep MED identical unless the user asks for it to change.
- Detection score (does the screen show what the radar reports?):
  `g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/score.cpp src/scene.cpp -o score.exe`
  then `score.exe tools/radar_replay/desk_24min_log.txt 1` (last arg = sensitivity 0..3).
  `desk_24min_log.txt` is 24 min of real frames with people at 0.9–3 m. Baseline at MED: **320 of 358
  pulses (89%), 0.6 s average delay**. Don't let filter changes lower this.
- Screen preview (writes PPM frames):
  `g++ -O2 -std=c++17 -Iinclude -Isrc tools/host_preview/preview.cpp src/renderer.cpp src/scene.cpp -o preview.exe`
- Raw radar logs come from building with `-DRADAR_LOG_RAW=1` (one `RAW ...` line per frame).

## Layout
- `include/config.h`: **every tunable**: pin map, LCD flags, radar filters, sensitivity modes, defaults.
- `src/main.cpp`: setup, the button (short / double / hold), and settings saved in NVS (`Preferences`, namespace `hbsensor`).
- `src/scene.*`: tracking, false-contact filters, the pulse/scan cycle, toasts. No Arduino calls.
- `src/renderer.*`: draws the screen strip by strip (no full framebuffer). No Arduino calls.
- `src/display.*`: ST7789 over esp_lcd SPI with DMA and double strip buffers.
- `src/ld2450.*`: HLK-LD2450 UART frame parser. `src/audio.*`: synthesised SFX to the MAX98357A over I2S.
- `src/diag/lcd_diag.cpp`: the standalone LCD wiring diagnostic (env `lcd-diag`), kept out of the main build.
- `case/case.py`: the build123d enclosure. It writes `case/print/*.stl`; `case/out/` holds the assembled STLs.
- `docs/images/`: generated (except the photos) by `tools/make_images.py`, `case/render.py` (Blender) and
  `tools/make_diagrams.py`. Rerun them after changing pins, the screen or the case; commands are in the build guide under "Documentation images".

## Hardware gotchas
- **GPIO6 is tied to the battery-sense divider (100 nF)** on the Waveshare kit, so it can't carry
  SPI SCK. LCD SCK is on GPIO24.
- Pins to avoid: 7, 25–28 (straps, 27 = RGB LED), 11/12 (UART0 log), 13/14 (USB), 15 (PSRAM), 6.
- The firmware reads the radar's settings at boot and prints `[radar] firmware / tracking mode / zone filter`.
  Expected: V2.04.23101915, multi (2), zone filter off. The radar is mounted long side vertical in the case,
  which is the orientation Hi-Link's datasheet specifies (Fig. 6), so don't "fix" that.
- "Doesn't pick people up" (2026-11-28): the firmware is ruled out. It draws what the radar reports
  (see the score tool). Remaining suspects are upstream: the radar's own detection range/latency in use,
  handheld motion, and the back lobe seeing the holder (Hi-Link recommends a metal back plate).
- The LD2450 reports a persistent ghost (probably the holder seen through the module's back),
  sliding in range with Doppler ≤ 8 cm/s. The filters in `scene.cpp` handle this. The real fix is
  a grounded shield behind the radar.

## Conventions and preferences
- Keep tunables in `config.h` with a one-line comment that says what they do in user terms.
- Settings that the button changes are persisted. Clamp them on load (`% count`).
- Filter tuning: replay logs before flashing. Don't make filters so strict that still people vanish
  (that went wrong before: a ratio-based Doppler check, and an 800 mm min range).
- Case design: a plain box with a flat or sloped lid, heat-set inserts and screws only. No clever clips or snap fits.
