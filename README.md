# Heartbeat Sensor

A handheld 24 GHz radar "motion tracker" that shows people in front of you as fading blips on a sonar-style screen.

![Heartbeat Sensor case, front view](case/out/front.png)

Every second a scan wave sweeps out from you (the "heartbeat"). When it reaches a person, a red blip
flashes at their position and fades until the next pulse, and a short double blip plays whose pitch
rises as they get closer. Each pulse itself starts with a sonar ping. The sensor is a mmWave radar, so it works in the dark, through the plastic of its own
case, and on people who are standing still.

## How it works

An HLK-LD2450 radar reports up to three targets about 11 times a second. The ESP32-C5 filters those
reports (to remove the holder, reflections and duplicate dots), turns confirmed contacts into blips
timed to the scan wave, draws the screen strip by strip over SPI with DMA, and synthesises the sounds
on the fly for an I2S amplifier. One button changes sensitivity, brightness and range.

```
                    UART 256000 baud
  HLK-LD2450  ----------------------->  ESP32-C5  ---- SPI 40 MHz + DMA ---->  ST7789 LCD (320x240)
  24 GHz radar  <---- config cmds ----   (Waveshare
                                          C5 kit)  ---- I2S 16 kHz --------->  MAX98357A amp -> speaker
                                            ^
                                            |  GPIO2 (to GND)
                                          button
```

The full explanation (filters, pulse cycle, renderer, audio) is in
[docs/BUILD_GUIDE.md](docs/BUILD_GUIDE.md#8-how-it-works).

## Gallery

| Closed | Exploded | Side |
|---|---|---|
| ![Closed case](case/out/closed.png) | ![Exploded view](case/out/exploded.png) | ![Side view](case/out/side.png) |

## Features

- Sonar-style display: a scan wave every 1 s, red blips that hold for 120 ms and are gone after about 0.9 s.
- Tracks up to 3 people over +/-60 degrees, out to 6 m (selectable 6 / 4 / 2 m range).
- False-contact filters: minimum range, multi-frame confirmation, a range-vs-Doppler ghost check and
  duplicate merging. Four sensitivity presets.
- Distance-pitched contact sound, sonar ping, button click and boot chime, all synthesised (no audio files).
- Status bar with range, contact count and sound level; a "NO RADAR" warning if the radar stops talking.
- Settings saved to flash and restored at power-on.
- Low RAM use: no full framebuffer; two 10 KB strip buffers with DMA double buffering.
- Parametric 3D-printed case (build123d) that checks its own fits; heat-set inserts and screws only.
- PC-side tools: radar log replay, a detection score, and a screen preview, all built with plain g++.
- A standalone LCD wiring diagnostic firmware.

## Parts

| Part | Notes |
|---|---|
| Waveshare ESP32-C5-WIFI6-KIT | 16 MB flash + PSRAM. Same pinout as the ESP32-C5-DevKitC-1. |
| HLK-LD2450 | 24 GHz mmWave radar, tracks up to 3 targets over +/-60 degrees, about 6 m |
| 2.0" ST7789V IPS LCD | 240 x 320 SPI, used in landscape |
| MAX98357A + small speaker | I2S class-D amp |
| 6 x 6 mm tactile switch, 7 mm tall | The one control button |
| 3D-printed case + inserts and screws | See [case/README.md](case/README.md) |

It runs on 5 V into the board's USB-C. The board's 5V pin feeds the radar and the amp.
The full bill of materials is in the [build guide](docs/BUILD_GUIDE.md#1-overview-and-what-youll-need).

### Wiring

| Signal | GPIO | Header pin |
|---|---|---|
| LCD CLK / SCL | 24 | J3-4 |
| LCD DIN / SDA | 8 | J1-9 |
| LCD CS | 9 | J1-10 |
| LCD DC | 10 | J1-11 |
| LCD RST | board RST | J1-2 |
| LCD BL (PWM) | 1 | J1-6 |
| Radar TX -> ESP RX | 0 | J1-5 |
| Radar RX <- ESP TX | 3 | J1-4 |
| Amp BCLK | 4 | J3-8 |
| Amp LRC | 5 | J3-9 |
| Amp DIN | 23 | J3-5 |
| Button (to GND) | 2 | J1-3 |

> **Note:** don't use GPIO6 for the LCD clock. On the Waveshare kit it's wired to the battery-sense
> divider and its 100 nF capacitor, which kills fast signals.

All pins are set in [include/config.h](include/config.h).

## Quick start

1. **Wire it** using the table above (power, ground and 5 V to the radar and amp as well).
2. **Print the case**: [case/print/box.stl](case/print/box.stl) and [case/print/lid.stl](case/print/lid.stl)
   in PLA or PETG, no supports. Don't use metal- or carbon-filled filament: it blocks the radar.
3. **Flash** with [PlatformIO](https://platformio.org/). Set `upload_port` / `monitor_port` in
   `platformio.ini` to your board's port first (COM9 is just the author's).
   ```sh
   pio run -e esp32-c5-waveshare -t upload    # build + flash the firmware
   pio device monitor                          # serial log at 115200
   ```
   Always name the env. A bare `pio run -t upload` also flashes the LCD diagnostic, last, over the firmware.
4. **Power on** from the board's **UART** USB-C port. You should see a splash screen with a progress
   bar, hear a three-note chime as it finishes, then see the radar fan. The serial log prints `[hbs] ready, free heap ...`.

Step-by-step details, expected serial output and troubleshooting are in the
[build guide](docs/BUILD_GUIDE.md).

## Controls

One button:

| Press | Action |
|---|---|
| Short press | Sensitivity: **LOW -> MED -> HIGH -> EXTRA HIGH** |
| Double press | Brightness: 100% -> 60% -> 30% |
| Hold 0.7 s | Range: 6 m -> 4 m -> 2 m |

A short press takes effect about 0.3 s after you let go (the firmware waits to see if it is a double
press). Each change clicks, shows a message on screen and is remembered after power off.

### Sensitivity modes

| Mode | Ignores closer than | Confirmation time (beyond 1.2 m) | Measured average delay | Use it when |
|---|---|---|---|---|
| LOW | 0.7 m | ~0.7 s | 0.8 s | Ghost contacts are a problem |
| MED (default) | 0.5 m | ~0.45 s | 0.6 s | Everyday use (tuned) |
| HIGH | 0.35 m | ~0.3 s | 0.7 s | You want closer contacts shown |
| EXTRA HIGH | 0.25 m | ~0.2 s | 0.8 s | You want to see everything; expect ghosts |

Inside 1.2 m a contact needs about twice as many frames to confirm. After that, its blip appears when
the next scan wave reaches it, which can add up to about 1 s. The measured delays come from the
detection score tool on `desk_24min_log.txt` (see the build guide).

## Repository layout

```
include/config.h     all settings: pins, display, radar filters, sensitivity modes, defaults
src/main.cpp         setup, loop, button, saved settings
src/scene.*          tracking, false-contact filters, pulse cycle, toasts
src/renderer.*       strip-by-strip screen drawing
src/display.*        ST7789 SPI + DMA driver
src/ld2450.*         radar UART parser and boot configuration
src/audio.*          synthesised sound effects over I2S
src/font*.h          bitmap fonts (generated by tools/gen_font.py)
src/diag/            standalone LCD diagnostic (env lcd-diag)
tools/               PC-side radar replay, detection score, screen preview, font generator
case/                parametric enclosure (build123d), printable STLs and renders
docs/                build guide
platformio.ini       build environments (pinned platform version)
```

## Documentation

- [docs/BUILD_GUIDE.md](docs/BUILD_GUIDE.md): parts, printing, wiring, flashing, assembly, how it works,
  troubleshooting and tuning.
- [case/README.md](case/README.md): case hardware and assembly steps.

## License

MIT. See [LICENSE](LICENSE).
