# Heartbeat Sensor

A handheld 24 GHz radar motion tracker. Every second a scan wave sweeps out from you (the
"heartbeat"), and people in front of the sensor show up as glowing blips that fade until the next
pulse. Each contact also plays a ping, pitched by distance. It works through thin walls of plastic,
in the dark, and on people standing still.

![Case](case/out/front.png)

## Hardware
| Part | Notes |
|---|---|
| Waveshare ESP32-C5-WIFI6-KIT | 16 MB flash + PSRAM. Same pinout as the ESP32-C5-DevKitC-1. |
| HLK-LD2450 | 24 GHz mmWave radar, tracks up to 3 targets over ±60°, about 6 m |
| 2.0" ST7789V IPS LCD | 240 × 320 SPI, used in landscape |
| MAX98357A + small speaker | I2S class-D amp |
| 6 × 6 mm tactile switch | The one control button |
| 3D-printed case | See [`case/README.md`](case/README.md) |

It runs on 5 V into the board's USB-C. The board's 5V pin feeds the radar and the amp.

### Wiring
| Signal | GPIO | Header pin |
|---|---|---|
| LCD CLK / SCL | 24 | J3-4 |
| LCD DIN / SDA | 8 | J1-9 |
| LCD CS | 9 | J1-10 |
| LCD DC | 10 | J1-11 |
| LCD RST | board RST | J1-2 |
| LCD BL (PWM) | 1 | J1-6 |
| Radar TX → ESP RX | 0 | J1-5 |
| Radar RX ← ESP TX | 3 | J1-4 |
| Amp BCLK | 4 | J3-8 |
| Amp LRC | 5 | J3-9 |
| Amp DIN | 23 | J3-5 |
| Button (to GND) | 2 | J1-3 |

> **Note:** don't use GPIO6 for the LCD clock. On the Waveshare kit it's wired to the battery-sense
> divider and its 100 nF capacitor, which kills fast signals.

All pins are set in [`include/config.h`](include/config.h).

## Controls
One button:

| Press | Action |
|---|---|
| Short press | Sensitivity: **LOW → MED → HIGH → EXTRA HIGH** |
| Double press | Brightness: 100% → 60% → 30% |
| Hold 0.7 s | Range: 6 m → 4 m → 2 m |

Settings are remembered after power off.

### Sensitivity modes
| Mode | Ignores closer than | Time to show a contact | Use it when |
|---|---|---|---|
| LOW | 0.7 m | ~0.7 s | Ghost contacts are a problem |
| MED (default) | 0.5 m | ~0.45 s | Everyday use (tuned) |
| HIGH | 0.35 m | ~0.3 s | You want faster response |
| EXTRA HIGH | 0.25 m | ~0.2 s | You want to see everything; expect ghosts |

## Building and flashing
The project uses [PlatformIO](https://platformio.org/) with the pioarduino ESP32 platform
**55.03.313** (Arduino core 3.3.13 / ESP-IDF 5.5.6). The version is pinned on purpose.

```sh
pio run -e esp32-c5-waveshare -t upload    # build + flash the firmware
pio device monitor                          # serial log at 115200
```

Plug USB into the board's **UART** USB-C port. The upload port (COM9) is set in `platformio.ini`; change it to match your machine.

Always name the env (`-e esp32-c5-waveshare`) when you upload. Without it, PlatformIO also flashes
the LCD diagnostic over the firmware.

### LCD diagnostic
If the screen stays blank, flash the standalone diagnostic and watch the serial monitor:
```sh
pio run -e lcd-diag -t upload && pio device monitor
```
It times each LCD pin, tries slow and fast bit-banged init, and then tries the real SPI driver,
narrating each step.

## Tools (run on a PC, no board needed)
The scene logic and renderer don't depend on the hardware, so they also build with any C++17 compiler.

**Radar replay.** Feeds a recorded radar log through the real filters and reports when contacts appear:
```sh
g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/replay.cpp src/scene.cpp -o replay
./replay tools/radar_replay/empty_room_log.txt
```
To record your own log, build with `-DRADAR_LOG_RAW=1` and save the serial output.

**Screen preview.** Renders simulated frames to PPM images:
```sh
g++ -O2 -std=c++17 -Iinclude -Isrc tools/host_preview/preview.cpp src/renderer.cpp src/scene.cpp -o preview
./preview out/
```

**Font generator.** `tools/gen_font.py` rebuilds `src/font_data.h` (needs Pillow and DejaVu Sans Mono).

## Project layout
```
include/config.h     all settings: pins, display, radar filters, behaviour
src/main.cpp         setup, loop, button, saved settings
src/scene.*          tracking, false-contact filters, pulse cycle
src/renderer.*       strip-by-strip screen drawing
src/display.*        ST7789 SPI + DMA driver
src/ld2450.*         radar UART parser
src/audio.*          synthesised sound effects over I2S
src/diag/            standalone LCD diagnostic
tools/               PC-side replay, preview and font tools
case/                parametric enclosure (build123d) + printable STLs
```

## Case
A wedge-shaped two-part print held together with heat-set inserts and screws.
See [`case/README.md`](case/README.md) for the parts list and assembly steps.
