<div align="center">

<img src="docs/images/hero.jpg" alt="Render of the Heartbeat Sensor: a black wedge-shaped box with a grey lid and a green sonar screen showing two red contacts" width="820">

# Heartbeat Sensor

**A handheld radar that shows the people in front of you as blips on a sonar screen.**

[![MIT license](https://img.shields.io/badge/license-MIT-ff7a2f)](LICENSE)
[![ESP32-C5](https://img.shields.io/badge/board-ESP32--C5-2b3038)](docs/BUILD_GUIDE.md#1-what-youll-need)
[![PlatformIO](https://img.shields.io/badge/build-PlatformIO-2b3038)](docs/BUILD_GUIDE.md#3-flash-the-bare-board)
[![3D-printed case](https://img.shields.io/badge/case-3D%20printed-2b3038)](case/README.md)

[**Build guide**](docs/BUILD_GUIDE.md) · [**Wiring**](#wiring) · [**Case and assembly**](case/README.md) · [**How it works**](docs/BUILD_GUIDE.md#8-how-it-works) · [**Troubleshooting**](docs/BUILD_GUIDE.md#9-troubleshooting)

</div>

Once a second, a scan wave sweeps out from you with a sonar ping. When it reaches a person, a red blip
flashes where they are and fades away, with a beep that gets higher the closer they are. It uses a 24 GHz
radar, so it works in the dark and through its own plastic case, and it can pick up people standing still.

<table>
<tr>
<td width="50%"><img src="docs/images/screen-demo.gif" alt="Animation of the screen: a scan wave sweeps out and red contacts light up and fade"></td>
<td width="50%"><img src="docs/images/screen-contact.png" alt="Still of the screen with two contacts at about 3.5 m and 2 m"></td>
</tr>
<tr>
<td align="center"><sub>The real drawing code, run on a PC with simulated people</sub></td>
<td align="center"><sub>Two contacts, with the scan wave passing the far one</sub></td>
</tr>
</table>

## The real thing

<table>
<tr>
<td width="50%"><img src="docs/images/photo-front.jpg" alt="Photo of the device on a desk, screen on, powered over USB-C"></td>
<td width="50%"><img src="docs/images/photo-inside.jpg" alt="Photo of the open case: screen on the lid, radar upright in its grooves, ESP32-C5 board and wiring"></td>
</tr>
<tr>
<td align="center"><sub>Built and running</sub></td>
<td align="center"><sub>Inside: screen on the lid, radar upright at the front, ESP32-C5 on the floor</sub></td>
</tr>
</table>

## Features

- **Tracks up to 3 people** over ±60°, out to 6 m. The range can be set to 6, 4 or 2 m.
- **Filters out false contacts**, with four sensitivity levels.
- **Live sound** with no audio files: sonar ping, contact beep, click and boot chime.
- **One button** for sensitivity, brightness and range. Settings survive power-off.
- **3D-printed case** that prints without supports and goes together with screws and heat-set inserts.
- **PC tools** to replay radar logs, score the filters and preview the screen without the hardware.

> [!NOTE]
> Despite the name, it doesn't measure a heartbeat: the "heartbeat" is the once-a-second pulse on the
> screen. It's a hobby project, not a medical, safety or security device. It can miss people, and it can
> show [ghost contacts](docs/BUILD_GUIDE.md#a-persistent-ghost-contact).

## How it works

![Block diagram: the radar talks to the ESP32-C5 over UART, which tracks, filters, pulses and draws, then drives the LCD over SPI and the amplifier over I2S](docs/images/system.svg)

The radar reports positions about 11 times a second. The ESP32-C5 matches those reports to people, drops
reflections and duplicates, and reveals each person when the scan wave reaches them. The
[build guide](docs/BUILD_GUIDE.md#8-how-it-works) covers the filters, renderer and audio in detail.

## Build one

**You'll need** the parts below, a 3D printer, a soldering iron, and a PC with
[PlatformIO](https://platformio.org/install). Order from the [full parts list](docs/BUILD_GUIDE.md#1-what-youll-need).

| Part | Notes |
|---|---|
| Waveshare ESP32-C5-WIFI6-KIT | With pin headers. 16 MB flash, 4 or 8 MB PSRAM. |
| HLK-LD2450 | 24 GHz radar module |
| 2.0" ST7789V LCD | 240 x 320, SPI, 50.3 x 37 mm board |
| MAX98357A and a small speaker | 4 or 8 ohm speaker |
| 6 x 6 mm tactile switch | 7 mm tall |
| Wires and power | Female-to-female jumpers, a Y-lead for 5 V, a USB-C **data** cable |
| Printed case and hardware | [M3 and M2 inserts, screws, washers](docs/BUILD_GUIDE.md#1-what-youll-need) |

<img src="docs/images/exploded.jpg" alt="Exploded view with twelve numbered parts, from the lid screws at the top to the box at the bottom" width="700">

**The steps.** Each one links to full instructions with a check at the end.

1. **[Print the case](docs/BUILD_GUIDE.md#2-print-the-case)**: [box.stl](case/print/box.stl) and
   [lid.stl](case/print/lid.stl), in PLA or PETG. No metal- or carbon-filled filament, because it blocks the radar.
2. **[Flash the bare board](docs/BUILD_GUIDE.md#3-flash-the-bare-board)** through its **UART** USB-C port:
   ```sh
   git clone https://github.com/HaiderAli3D/heartbeat-sensor.git
   cd heartbeat-sensor
   pio run -e esp32-c5-waveshare -t upload --upload-port COM5   # use your own port
   ```
3. **[Wire it up](docs/BUILD_GUIDE.md#4-wire-it-up)** using the diagram below.
4. **[Test it on the bench](docs/BUILD_GUIDE.md#5-test-it-on-the-bench)** before it goes in the case.
5. **[Assemble it](case/README.md#assembly)**: seven steps, each with a picture.

> [!IMPORTANT]
> Always include `-e esp32-c5-waveshare` when you upload. Without it, a screen test program is flashed over the
> firmware.

### Wiring

[![Wiring diagram: every connection between the ESP32-C5 board, LCD, radar, amplifier, speaker and button](docs/images/wiring.svg)](docs/images/wiring.svg)

The same connections are in a [table in the build guide](docs/BUILD_GUIDE.md#4-wire-it-up).

## Controls

| Press | Changes | Options |
|---|---|---|
| **Short** | Sensitivity | LOW → **MED** → HIGH → EXTRA HIGH |
| **Double** | Brightness | **100%** → 60% → 30% |
| **Hold** (0.7 s) | Range | **6 m** → 4 m → 2 m |

Defaults are in bold. Start on MED. Use LOW if you see ghosts, or HIGH to show people closer to you.
[More on the screen and settings](docs/BUILD_GUIDE.md#7-use-it).

## What's in the repo

| Path | What it is |
|---|---|
| [include/config.h](include/config.h) | Every setting: pins, filters, sensitivity levels, defaults |
| [src/](src) | Firmware: radar parser, tracking, renderer, display driver, audio |
| [case/](case) | Printable STLs, the parametric model (build123d) and the render script |
| [tools/](tools) | Radar replay and scoring, screen preview, image and diagram generators |
| [docs/BUILD_GUIDE.md](docs/BUILD_GUIDE.md) | Build, use, internals, troubleshooting and tuning |

## License

[MIT](LICENSE). Build it, change it, share it.
