# Heartbeat Sensor build guide

From a pile of parts to a working Heartbeat Sensor. Sections 1 to 7 take you through the build in order, with a
check at the end of each stage. Sections 8 to 10 are reference: how it works, troubleshooting and tuning.

```mermaid
flowchart LR
    A[Get the parts] --> B[Print the case] --> C[Flash the<br>bare board] --> D[Wire it up] --> E[Bench test] --> F[Assemble] --> G[Use it]
```

**Build**

1. [What you'll need](#1-what-youll-need)
2. [Print the case](#2-print-the-case)
3. [Flash the bare board](#3-flash-the-bare-board)
4. [Wire it up](#4-wire-it-up)
5. [Test it on the bench](#5-test-it-on-the-bench)
6. [Assemble it](#6-assemble-it)
7. [Use it](#7-use-it)

**Reference**

8. [How it works](#8-how-it-works)
9. [Troubleshooting](#9-troubleshooting)
10. [Tuning and development](#10-tuning-and-development)
11. [Credits and license](#11-credits-and-license)

---

## 1. What you'll need

<img src="images/exploded.jpg" alt="Exploded view with twelve numbered parts" width="700">

### Electronics

| Qty | Part | What to check when buying |
|---|---|---|
| 1 | Waveshare ESP32-C5-WIFI6-KIT | 16 MB flash, 4 or 8 MB PSRAM. The `-M` versions come with the headers soldered on. In the case, the header pins point away from the chip side. |
| 1 | HLK-LD2450 24 GHz radar | Usually comes with a 4-wire cable. Tested with radar firmware V2.04.23101915. |
| 1 | 2.0" ST7789V IPS LCD, SPI | 240 x 320. The case expects a 50.3 x 37.0 mm board with holes at ±21.75 and ±15.1 mm from its centre, and 6 mm standoffs. |
| 1 | MAX98357A I2S amplifier | |
| 1 | Small speaker, 4 or 8 ohm | 20 mm across is a good fit. |
| 1 | 6 x 6 mm tactile switch | 7 mm tall, so the plunger reaches through the lid. |
| - | Jumper wires | Female-to-female. The 5V pin feeds two modules, so you also need a splice or a Y-lead. |
| 1 | USB-C **data** cable and 5 V supply | Some charging cables carry no data and can't flash the board. |

### Case hardware

| Qty | Part | For |
|---|---|---|
| 4 + 4 | M3 heat-set inserts (4.6 mm OD x 5.7 mm) and M3 x 8 screws | Lid |
| 2 + 2 | M2 heat-set inserts (3.6 mm OD x 3 mm) and M2 x 5 screws | ESP32 board |
| 4 | Screws for the screen's standoffs (M2 x 6 if they are M2) | Screen |
| 8 | M2 washers, about 0.3 mm thick | Two under each screen standoff |
| - | Foam tape | Amp and speaker |
| - | Hot glue | Button |
| - | PLA or PETG filament | Not metal- or carbon-filled |

### Tools

- 3D printer
- Soldering iron and solder, for the wires and the heat-set inserts
- Heat-shrink or electrical tape
- Hot glue gun
- Small screwdrivers or hex keys for M2 and M3
- PC running Windows, macOS or Linux
- Optional: a multimeter

---

## 2. Print the case

| File | Orientation |
|---|---|
| [case/print/box.stl](../case/print/box.stl) | Open side up |
| [case/print/lid.stl](../case/print/lid.stl) | Top face down (already flipped) |

- **PLA or PETG only.** Metal- or carbon-filled filament blocks the radar.
- **No supports.** The two bars on the lid print as bridges.
- **Don't scale it.** The 3.8 mm front wall is about half a wavelength at 24 GHz, which lets the radar see
  through it. Print that wall solid if you can: use 100% infill, or enough walls to fill 3.8 mm.

If your parts have different sizes, [change the case parameters](#case-parameters) before you print.

**✅ Check:** the ESP32 board drops into the box, and the radar slides down its two grooves.

---

## 3. Flash the bare board

Flash the board before you connect anything. If something goes wrong later, you'll know the board itself works.

### Install PlatformIO and get the code

Pick one. Both need [Git](https://git-scm.com/downloads).

- **Command line:** with [Python 3](https://www.python.org/downloads/) installed, run `pip install platformio`.
- **VS Code:** install the [PlatformIO extension](https://platformio.org/install/ide?install=vscode), then open
  *PlatformIO > Quick Access > Miscellaneous > PlatformIO Core CLI* and use that terminal for every `pio`
  command here. A normal terminal may not find `pio`.

Then get the code:

```sh
git clone https://github.com/HaiderAli3D/heartbeat-sensor.git
cd heartbeat-sensor
```

### Find your port

Plug the USB-C cable into the board's **UART** port (it's labelled), then run:

```sh
pio device list
```

Look for the CH343 USB-serial device: something like `COM5` on Windows, `/dev/ttyACM0` or `/dev/ttyUSB0`
on Linux, or a `/dev/cu.` name on macOS. If nothing new appears, try another cable, then the
[CH343 driver](https://www.wch-ic.com/downloads/CH343SER_EXE.html) (Windows). On Linux, "permission denied" means
your user needs to be in the `dialout` group (`uucp` on some systems).

### Flash it

Sound starts on low. To change that, set `DEFAULT_VOLUME` in `include/config.h` now (0 mute, 1 low, 2 high).

Put your own port in place of `COM5`:

```sh
pio run -e esp32-c5-waveshare -t upload --upload-port COM5
pio device monitor -p COM5 -b 115200
```

The first build downloads the toolchain, so it takes a while. Press `Ctrl+C` to leave the monitor.

> [!IMPORTANT]
> Always include `-e esp32-c5-waveshare`. Without it, PlatformIO flashes both programs in this project and the
> LCD test program goes on last, over the firmware.

> [!TIP]
> `platformio.ini` sets the port to the author's `COM9`. Passing your port on the command line overrides it, so
> you don't need to edit the file.

**✅ Check:** press the board's RST button. The monitor prints `[radar] no reply to config commands ...` (there's
no radar yet) and then `[hbs] ready, free heap ...`.

### Windows: path errors

ESP-IDF builds create very long paths. If the build fails with path errors, move PlatformIO's files to a short
folder:

```powershell
$env:PLATFORMIO_CORE_DIR = 'C:\pio'
pio run -e esp32-c5-waveshare
```

Set the variable every time you build, or the platform is downloaded again to the default location. If `pio`
isn't on your PATH, use the full path to it (for example `C:\pio\penv\Scripts\pio.exe`).

### Don't update the platform

`platformio.ini` pins pioarduino **55.03.313** (Arduino core 3.3.13, ESP-IDF 5.5.6) on purpose. The "stable" URL
now pulls Arduino core 4 and ESP-IDF 6, which this firmware isn't written for.

---

## 4. Wire it up

**Unplug the USB cable first.** The pins are set in [include/config.h](../include/config.h).

[![Wiring diagram: every connection between the ESP32-C5 board, LCD, radar, amplifier, speaker and button](images/wiring.svg)](images/wiring.svg)

J1 is the header that starts with 3V3, and J3 is the one opposite. Pin 1 is at the end furthest from the USB-C
ports. Those names aren't printed on the board, and Waveshare's schematic calls the headers P1 and P2.

**Solder these first:**

- Header pins on the amp, if yours came loose
- Two wires on the button. On a four-leg switch, use two **diagonally opposite** legs.
- Two wires from the speaker to the amp's + and - outputs
- A Y-lead for 5 V: one end for J1-14, the other two for the radar and the amp

Then plug in the rest:

| Module | Module pin | Board pin | Header position |
|---|---|---|---|
| **LCD** | VCC | 3V3 | J1-1 |
| | GND | GND | any GND |
| | DIN (or SDA) | GPIO8 | J1-9 |
| | CLK (or SCK, SCL) | GPIO24 | J3-4 |
| | CS | GPIO9 | J1-10 |
| | RST | RST | J1-2 |
| | DC | GPIO10 | J1-11 |
| | BL | GPIO1 | J1-6 |
| **Radar** | 5V | 5V | J1-14 |
| | RX | GPIO3 | J1-4 |
| | TX | GPIO0 | J1-5 |
| | GND | GND | any GND |
| **Amp** | VIN | 5V | J1-14 |
| | GND | GND | any GND |
| | DIN | GPIO23 | J3-5 |
| | BCLK | GPIO4 | J3-8 |
| | LRC | GPIO5 | J3-9 |
| | + and - | Speaker | |
| **Button** | leg 1 | GPIO2 | J1-3 |
| | leg 2 | GND | any GND |

GND is on J1-15, J3-1, J3-12 and J3-15.

- **The radar's TX and RX cross over.** Both wires are needed, because the firmware also sends the radar settings.
- **The LCD runs from 3.3 V** to match the ESP32's logic level. If your module's label says otherwise, follow
  its label.
- **Leave the amp's SD and GAIN pins empty.** That gives the default 9 dB gain.
- **The button needs no resistor.**
- **Module pin orders vary.** Go by the printed labels, not the position or the wire colour.

### Pins to avoid

| Pin | Why |
|---|---|
| GPIO6 | Tied to the Waveshare board's battery sensing, with a 100 nF capacitor that ruins fast signals. This is why the LCD clock is on GPIO24. |
| VBAT (pin 16 on both headers) | The battery rail. It's right next to GND, so count carefully. |
| GPIO7, 25, 26, 27, 28 | Read at boot. GPIO27 also drives the RGB LED. |
| GPIO11, 12 | The serial log |
| GPIO13, 14 | Native USB |
| GPIO15 | PSRAM |

**✅ Check:** before you plug it in, confirm that 5V goes only to the radar and the amp, and that nothing is on
VBAT. With a multimeter, check that 5V, 3V3 and GND aren't shorted together.

---

## 5. Test it on the bench

Plug the **UART** port in, open the monitor (`pio device monitor -p COM5 -b 115200`), then press the board's
**RST** button to see the start-up messages.

| 1. Starting | 2. Running | If you see this |
|---|---|---|
| ![Splash screen with a progress bar](images/screen-splash.png) | ![Sonar screen with two contacts](images/screen-contact.png) | ![Sonar screen with a NO RADAR, CHECK RADAR WIRING warning](images/screen-noradar.png) |
| Progress bar, then a three-note chime | A scan wave and a ping every second | [The radar isn't talking](#no-radar-on-screen) |

A healthy start looks like this in the monitor:

```
[radar] firmware V2.04.23101915
[radar] tracking mode: multi (2)
[radar] zone filter: type 0 (off) ...
[hbs] ready, free heap N bytes
[hbs] 30.1 fps | radar frames N | T1 x,y T2 x,y T3 x,y mm
```

The last line repeats every 2 seconds and is the best health check. Expect about 30 fps and a `radar frames`
number that keeps climbing by about 11 a second. T1 to T3 are the raw positions the radar reports, with `0,0`
for an empty slot.

Now stand the radar on its short edge with the socket at the top and the antennas facing you. Step back
2 m and wait a few seconds.

**✅ Check:**

- [ ] The picture is upright and the contacts are red
- [ ] `radar frames` keeps climbing
- [ ] A red blip appears where you're standing
- [ ] You hear a ping every second
- [ ] A short press of the button shows a `SENSITIVITY` message

If any of these fail, go to [Troubleshooting](#9-troubleshooting) before you close the case.

### Error lines

| Line | Meaning |
|---|---|
| `[radar] no reply to config commands: check the ESP TX (GPIO3) -> radar RX wire` | The radar never answered. If `radar frames` still climbs, only the GPIO3 wire is wrong. |
| `[radar] firmware version: no reply` or `[radar] zone filter: no reply` | One question to the radar went unanswered. |
| `[radar] set multi-target: ok, mode now 2` | Not an error: the radar was in another mode and the firmware switched it. `FAILED` means it couldn't. |
| `[hbs] display init failed: check LCD wiring` | The LCD driver didn't start. See [Blank screen](#blank-screen). |
| `[hbs] LCD <step> failed: <error>` | The LCD driver step that failed, and why. |
| `[hbs] I2S audio init failed` | The audio driver didn't start. Everything else still works. |
| `[hbs] out of memory for frame maps` | Not enough memory for the renderer (about 154 KB). The firmware stops here. |

---

## 6. Assemble it

<table>
<tr>
<td><img src="images/step-1.jpg" alt="Step 1: heat-set inserts"></td>
<td><img src="images/step-2.jpg" alt="Step 2: ESP32 board"></td>
<td><img src="images/step-3.jpg" alt="Step 3: radar"></td>
<td><img src="images/step-4.jpg" alt="Step 4: amp and speaker"></td>
</tr>
<tr>
<td align="center">1. Inserts</td><td align="center">2. ESP32</td><td align="center">3. Radar</td><td align="center">4. Amp, speaker</td>
</tr>
<tr>
<td><img src="images/step-5.jpg" alt="Step 5: screen"></td>
<td><img src="images/step-6.jpg" alt="Step 6: button"></td>
<td><img src="images/step-7.jpg" alt="Step 7: lid"></td>
<td></td>
</tr>
<tr>
<td align="center">5. Screen</td><td align="center">6. Button</td><td align="center">7. Lid</td><td></td>
</tr>
</table>

**Follow the [seven assembly steps](../case/README.md#assembly)** in the case guide.

Three things are easy to get wrong:

- **The radar stands upright**, socket at the top and antennas facing the front wall. Hi-Link's datasheet
  specifies this (Fig. 6). If contacts appear mirrored left to right, set `RADAR_FLIP_X` in `config.h`
  instead of turning the radar.
- **The ESP32 board goes in chips down**, so its two headers swap sides compared with the wiring diagram.
- **The screen fits both ways round.** Its row of pins goes beside the bar nearest the button.

**✅ Check:** run the bench test again with the lid on.

---

## 7. Use it

Point the tall end, with the framed window, at the area you want to scan. Hold it by the sides and keep it
steady, because moving the device makes everything appear to move.

![Annotated screenshot: range, contacts, sound, range rings, scan wave, contact and your own position](images/screen-guide.svg)

### Controls

| Press | Changes | Options |
|---|---|---|
| **Short** | Sensitivity | LOW → **MED** → HIGH → EXTRA HIGH |
| **Double** (second press within 0.3 s) | Brightness | **100%** → 60% → 30% |
| **Hold** (0.7 s) | Range | **6 m** → 4 m → 2 m |

Defaults are in bold. Each change clicks, shows a message for about 1.5 s, and is saved for next time. A short
press takes effect 0.3 s after you let go, because the firmware waits to see whether it's a double press:

```mermaid
flowchart LR
    P([Press]) --> H{Held for<br>0.7 s?}
    H -- yes --> R[Range]
    H -- no --> D{Pressed again<br>within 0.3 s?}
    D -- yes --> B[Brightness]
    D -- no --> S[Sensitivity]
```

The volume has no button. To change it, set `DEFAULT_VOLUME` in `config.h` (0 mute, 1 low, 2 high) and flash again.
Once you've used the button, the saved volume takes priority, so clear the saved settings first with
`pio run -e esp32-c5-waveshare -t erase --upload-port COM5`.

### What it can see

![Top view of the radar's 120 degree fan with the 2, 4 and 6 m ranges and the near and ignored zones](images/radar-coverage.svg)

### Sensitivity modes

| Mode | Ignores closer than | Frames to confirm (beyond 1.2 m) | Frames to confirm (inside 1.2 m) | Ghost range-rate limit | Use it when |
|---|---|---|---|---|---|
| LOW | 700 mm | 8 (~0.7 s) | 14 | 40 cm/s | You see ghosts |
| **MED** | 500 mm | 5 (~0.45 s) | 10 (~0.9 s) | 50 cm/s | Everyday use |
| HIGH | 350 mm | 3 (~0.3 s) | 6 | 70 cm/s | You want closer contacts shown |
| EXTRA HIGH | 250 mm | 2 (~0.2 s) | 3 | 100 cm/s | You want to see everything, ghosts included |

Once confirmed, a person appears when the next scan wave reaches them, which adds up to about 1 s.
[How the filters work](#false-contact-filters).

---

## 8. How it works

### Architecture

[src/main.cpp](../src/main.cpp) owns one instance each of the display, renderer, scene, radar parser
and audio engine, and runs them from Arduino's `setup()` and `loop()`. Almost every number you might
change is in [include/config.h](../include/config.h).

**Boot.** `setup()` opens the serial port at 115200, enables the button pull-up and loads the saved
settings from NVS. It starts the LCD with the backlight off, shows the splash, then turns the backlight
on at the saved level. The renderer then precomputes its background maps while the splash shows
progress. Next it starts I2S audio and plays the boot chime, starts the radar on UART1 at 256000 baud
(which reads and prints the radar configuration), starts the scene and prints the ready line. A display
or audio failure is logged and boot continues; running out of memory for the renderer halts.

**Loop.** The main loop never sleeps. Each pass it reads any new radar frame and feeds it to the scene,
polls the button, advances the pulse animation (which may ask for a ping or contact sound) and draws
one complete frame. The frame rate is however fast a frame can be drawn, about 30 fps.

```mermaid
flowchart LR
    R[Radar frame<br>about 11 a second] --> T[Tracking] --> F[Filters] --> P[Pulse cycle] --> D[Renderer] --> L[LCD]
    P --> A[Audio task] --> S[Speaker]
    B[Button] -- sensitivity --> F
    B -- range --> P
    B -- brightness --> L
```

### Radar frames

The HLK-LD2450 talks to the ESP32-C5 at 256000 baud, 8N1 ([src/ld2450.cpp](../src/ld2450.cpp)).

**Boot configuration.** Command packets have the form
`FD FC FB FA | length | command | value | 04 03 02 01` (little endian), and each reply is an ACK
carrying `command | 0x0100` and a status word. At boot the firmware:

1. enables configuration mode (`0x00FF`), trying up to 3 times;
2. reads the firmware version (`0x00A0`);
3. queries the tracking mode (`0x0091`);
4. queries the zone filter (`0x00C1`);
5. switches to multi-target (`0x0090`) if the mode is not 2;
6. ends configuration mode (`0x00FE`).

**Data frames.** After that the radar streams 30-byte frames, about 11 per second: the header
`AA FF 03 00`, three 8-byte target slots, and the tail `55 CC`. The parser looks for the header byte by
byte, checks the tail, and drops anything malformed. Each slot holds x (mm left/right, + is right),
y (mm straight ahead), speed (Doppler, cm/s) and a distance-resolution field. x, y and speed use
sign-magnitude encoding (a set top bit means positive). An all-zero slot means no target, and a slot is
valid only when y > 0.

### Tracking

The radar's raw reports are noisy, so the screen never draws them directly
([src/scene.cpp](../src/scene.cpp)). The scene keeps up to three tracks:

- **Association by position, not slot.** Each measurement goes to the nearest existing track within
  1200 mm (`RADAR_TRACK_GATE_MM`), closest pair first. The radar reshuffles its three slots as people
  come and go, and matching by slot number would restart a person's confirmation each time.
- **Smoothing.** A new track starts at the raw position; after that, each frame moves it halfway
  towards the new measurement.
- **Dropping.** A track with no measurement for more than 400 ms is dropped.
- **New tracks.** Leftover measurements start new tracks in a free slot, or replace the stalest track.
- **History.** Each track keeps its last 16 readings (about 1.4 s): time, range and Doppler speed.

### False-contact filters

Most of the filtering exists because of one hardware effect: the radar also sees backwards through its
own module, so the person holding the device shows up as a persistent "ghost" that slides in range
while showing almost no Doppler speed (8 cm/s or less). The radar also sometimes splits one person into
two dots. Four filters deal with this:

1. **Minimum range.** Anything closer than the mode's minimum range (500 mm on MED) is discarded before
   tracking. That close, it is the holder's own hands or body.
2. **Kinematics (ghost) check.** Over the last 1000 ms of history, the filter compares how fast the
   track's range changed with the largest Doppler speed the radar reported. A real person walking
   towards or away from you shows Doppler. If the range moved faster than the mode's ghost rate
   (50 cm/s on MED) while Doppler never exceeded 8 cm/s, the track is treated as a ghost: it is hidden
   and must earn its confirmation again from zero. Only a clear mismatch is rejected, and the check
   passes when there is less than about 600 ms of history.
3. **Confirmation.** A track must be seen in several frames in a row before it is shown: 5 frames
   (about 0.45 s) on MED. Inside 1200 mm (`RADAR_NEAR_MM`), where the holder's reflections sit, it needs
   10 frames (about 0.9 s).
4. **Duplicate merging.** Among confirmed tracks, a track is hidden if a better track (more hits, then
   nearer) looks like the same person: either within a merge radius of 25% of the range, clamped to
   600..1200 mm (side-by-side dots from a rough angle estimate), or on nearly the same bearing (within
   6 degrees) and up to 1500 mm further away (a reflection behind them). A track closer than 600 mm
   (`RADAR_HOLDER_MM`), which is most likely the holder, is never allowed to hide someone further out.

```mermaid
flowchart TD
    A[Radar report] --> B{Closer than the<br>minimum range?}
    B -- yes --> X1[Dropped: your own<br>hands or body]
    B -- no --> C[Match to the nearest track]
    C --> D{Range moving, but<br>almost no Doppler?}
    D -- yes --> X2[Ghost: hidden,<br>starts again from zero]
    D -- no --> E{Seen in enough<br>frames in a row?}
    E -- not yet --> X3[Wait]
    E -- yes --> G{Duplicate of a<br>stronger track?}
    G -- yes --> X4[Hidden]
    G -- no --> H[Shown when the next<br>scan wave reaches it]
```

Finally, a track is drawn only if it is confirmed, not a duplicate, within the selected range and
inside the +/-60 degree fan.

These filters were tuned against recorded logs. Making them too strict makes still people vanish:
earlier attempts with a ratio-based Doppler check and an 800 mm minimum range both did this.

### Sensitivity modes

Each sensitivity mode is a row of four numbers: minimum range, confirm frames, near confirm frames and
ghost rate (see the [table in section 7](#sensitivity-modes)). LOW is stricter, HIGH and EXTRA HIGH are
faster and reach closer but let more false contacts through. MED is the default and the regression
baseline. An out-of-range index falls back to MED.

### Pulse cycle

- A new pulse (the "heartbeat") starts every 1000 ms (`PULSE_PERIOD_MS`). It plays a ping, but only
  while the radar is alive.
- The scan wave front sweeps from you to the edge of the fan in 367 ms (`WAVE_TRAVEL_MS`), with a 70 px
  fading tail.
- When the wave reaches a visible contact, a blip is placed there and the contact sound plays. Each
  contact is revealed at most once per pulse.
- A blip stays at full brightness for 120 ms, then fades along a squared curve and is gone at 933 ms
  (`BLIP_FADE_MS`). At most 12 blips are kept.
- If no valid radar frame arrives for 1500 ms (`RADAR_TIMEOUT_MS`), pings and contacts stop and the
  NO RADAR warning appears.
- Toasts (setting messages) stay fully visible for 1.2 s and fade over 0.3 s.

### Display: strip renderer and DMA double buffering

The LCD is an ST7789 IPS panel, 240 x 320 portrait natively, rotated to 320 x 240 landscape by the
`LCD_SWAP_XY` / `LCD_MIRROR_*` flags. It is driven through ESP-IDF's `esp_lcd` driver over SPI2 at
40 MHz with DMA ([src/display.cpp](../src/display.cpp)).

A full 320 x 240 frame in 16-bit colour needs about 150 KB, so the firmware never holds one. It draws
the screen as 15 strips of 16 rows (about 10 KB each) using two strip buffers in DMA-capable RAM. While
DMA sends strip N to the panel, the CPU draws strip N+1 into the other buffer. An interrupt signals
each finished transfer, and the CPU waits only if it gets two strips ahead.

Most of the picture never changes: the green fan gradient, range rings, bearing lines, tick marks,
vignette, scanline effect and the "you" chevron. [src/renderer.cpp](../src/renderer.cpp) computes all
of it once at boot (behind the splash) into a 1-byte-per-pixel palette image, plus a second map of
each pixel's distance from the apex, which makes the scan wave cheap to draw. Together these take
about 154 KB, from internal RAM if possible, otherwise PSRAM. Each frame expands the background for a
strip and layers the moving parts on top: the scan wave, red blips with a soft glow, range labels, the
status bar, the NO RADAR box and toasts. Text uses two anti-aliased DejaVu Sans Mono Bold bitmap fonts
(7 x 14 and 12 x 24).

### Audio: synthesised sound

There are no audio files ([src/audio.cpp](../src/audio.cpp)). A background FreeRTOS task mixes up to
six decaying sine-wave voices in fixed-point maths and writes them to the MAX98357A over I2S at 16 kHz,
16-bit. Commands reach it through a queue, so drawing never waits on audio. When the voices finish it
writes a short run of silence so the amplifier never repeats a stale buffer.

| Sound | When | What it is |
|---|---|---|
| Ping | Start of each pulse, while the radar is OK | 1180 Hz with 2360 Hz and 590 Hz partials |
| Contact | When the wave first reveals a contact in a pulse | A short double blip; pitch = 2600 - (distance / 6000 mm) x 1400 Hz, floor 1100 Hz, so closer is higher |
| Click | Every button action | 1500 Hz, 25 ms |
| Boot | Once after setup | Rising 880, 1320, 1760 Hz arpeggio |

Volume levels are mute, low and high. At mute nothing is queued.

### Saved settings (NVS)

Settings live in NVS through Arduino's `Preferences`, namespace `hbsensor`, as single bytes: `range`,
`vol`, `bright` and `sens`. All four are written after every button action. On load each is clamped
with a modulo (`% 3`, or `% 4` for sensitivity), so a corrupt value can't break anything.

---

## 9. Troubleshooting

Start here, with the serial monitor open:

```mermaid
flowchart TD
    A{Anything in the<br>serial monitor?} -- no --> A1[Check the port and cable:<br>Upload fails or the monitor shows nothing]
    A -- yes --> B{Press RST. Does it<br>print hbs ready?}
    B -- no --> B1[Look the message up<br>in Error lines]
    B -- yes --> C{Picture on<br>the screen?}
    C -- no --> C1[Blank screen]
    C -- yes --> D{NO RADAR<br>warning?}
    D -- yes --> D1[NO RADAR on screen]
    D -- no --> E{People<br>shown?}
    E -- no --> E1[People aren't picked up]
    E -- "too many" --> E2[A persistent ghost contact]
```

Jump to: [upload or monitor](#upload-fails-or-the-monitor-shows-nothing) ·
[error lines](#error-lines) · [blank screen](#blank-screen) · [no radar](#no-radar-on-screen) ·
[people not picked up](#people-arent-picked-up-or-show-up-late) · [ghosts](#a-persistent-ghost-contact) ·
[no sound](#no-sound)

### Blank screen

1. Check the serial log for `[hbs] display init failed` or `[hbs] LCD <step> failed: <error>`.
2. Make sure the LCD clock is on **GPIO24**, not GPIO6 (see [pins to avoid](#pins-to-avoid)).
3. Flash the LCD diagnostic and watch the serial monitor:
   ```sh
   pio run -e lcd-diag -t upload --upload-port COM5
   pio device monitor -p COM5 -b 115200
   ```
   It prints the chip, PSRAM and pin map, then runs a cycle and tells you what you should see at each step:
   - **Pin self-test:** drives each LCD pin and times its rise and fall. A pin slower than 1 us is
     flagged SLOW (a capacitor or a short, like the GPIO6 problem) and one that never reaches the level
     is flagged STUCK.
   - **Slow bit-banged init:** a red square at the top left, for 5 s.
   - **Fast bit-bang:** full-screen green for 3 s, then blue for 3 s.
   - **Hardware SPI:** the same `esp_lcd` path as the firmware, full-screen white for 5 s, printing every
     driver result and the GPIO routing.
   - At the end of each cycle, send `m` within 4 s to hold each pin HIGH for 3 s in turn so you can
     check it with a multimeter at the LCD connector.
4. Flash the real firmware again afterwards, with `-e esp32-c5-waveshare`.

### Wrong colours, mirrored or upside-down picture

Change the flags in `config.h`: `LCD_INVERT_COLORS` (photo-negative colours), `LCD_BGR` (red and blue
swapped, so blips look blue), and `LCD_MIRROR_X` / `LCD_MIRROR_Y` (flip both to rotate 180 degrees).
If the picture speckles, lower `LCD_SPI_HZ`.

### NO RADAR on screen

No valid radar frame for 1.5 s. Check the radar's 5 V and GND and the radar TX -> GPIO0 wire. The
`radar frames` count in the status line should climb about 11 per second.

### No sound

- Check the status bar. If it says SOUND OFF, the saved volume is mute (see [Controls](#controls)).
- Check the amp's 5 V and GND, then GPIO4 (BCLK), GPIO5 (LRC) and GPIO23 (DIN).
- Check that the speaker is on the amp's + and - outputs and that SD isn't tied to GND, which mutes the amp.
- Look for `[hbs] I2S audio init failed` in the monitor.
- There's no ping while the NO RADAR warning is showing. That's normal.

### People aren't picked up, or show up late

The firmware draws what the radar reports. The detection score tool
([section 10](#detection-score)) shows that on recorded data. If contacts are missing or slow, look
upstream:

- **The radar's own range and latency.** Watch the `T1 / T2 / T3` positions in the status line: if the
  radar isn't reporting someone, the screen can't show them.
- **Confirmation time.** On MED a contact needs about 0.45 s (0.9 s inside 1.2 m) of radar frames
  before it is confirmed, and its blip then appears when the next scan wave reaches it, up to about 1 s
  later. HIGH confirms sooner but isn't faster overall: on the desk log the average delay is 0.6 s on
  MED and 0.7-0.8 s on HIGH and EXTRA HIGH.
- **Handheld motion.** Moving the device moves everything relative to the radar.
- **The back lobe.** The radar also sees backwards and can see the holder. Hi-Link recommends a metal
  back plate; a grounded shield behind the radar is the real fix.
- **The case.** Use PLA or PETG, not metal- or carbon-filled filament.

### A persistent ghost contact

The LD2450 reports a persistent ghost, probably the holder seen through the back of the module, that
slides in range with Doppler of 8 cm/s or less. The filters only drop it while it slides; on MED it is
still drawn most of the time (the 74% replay baseline on `empty_room_log.txt` is this ghost). To get
rid of it:

- Switch to LOW sensitivity.
- Add a grounded metal shield behind the radar.
- Record a RAW log and tune with the replay tools ([section 10](#10-tuning-and-development)).

### Radar configuration looks wrong

Expected boot lines: firmware `V2.04.23101915`, tracking mode `multi (2)`, zone filter off. If you see
`no reply to config commands`, check the ESP TX (GPIO3) -> radar RX wire. If the zone filter is on, the
radar itself is ignoring part of the field; the firmware does not change that setting.

### Upload fails or the monitor shows nothing

- Use the board's **UART** USB-C port. In the case, that's the left one when you look at the rear.
- Use a USB-C cable that carries data.
- Give your own port: `--upload-port COM5` to upload and `-p COM5` for the monitor. Without them,
  `platformio.ini` uses the author's COM9. `pio device list` shows what's connected.
- The monitor runs at 115200 baud.
- If the upload can't connect, hold BOOT, tap RST, let go of BOOT and try again.
  Both buttons are under the board, so in the case you have to take the board out first.

### The board runs the LCD diagnostic instead of the firmware

You uploaded without `-e`, so both environments were flashed and `lcd-diag` went last. Upload again with
`pio run -e esp32-c5-waveshare -t upload --upload-port COM5`.

### The build pulls Arduino core 4 / ESP-IDF 6 or fails to compile

The `platform` line in `platformio.ini` must stay pinned to the 55.03.313 release zip. If it was changed
to the "stable" URL, restore it. On Windows, path-length errors are fixed with a short
`PLATFORMIO_CORE_DIR` (see [section 3](#windows-path-errors)).

---

## 10. Tuning and development

### config.h tunables

Every tunable lives in [include/config.h](../include/config.h), each with a one-line comment.

| Group | Settings |
|---|---|
| Pins | `PIN_LCD_*`, `PIN_RADAR_RX/TX`, `PIN_I2S_*`, `PIN_BUTTON` |
| Display | `LCD_SPI_HZ` (40 MHz), `LCD_INVERT_COLORS`, `LCD_BGR`, `LCD_SWAP_XY`, `LCD_MIRROR_X/Y`, `LCD_BL_ACTIVE_HIGH` |
| Radar | `RADAR_BAUD` (256000), `RADAR_FLIP_X`, `RADAR_FOV_DEG` (60), `RADAR_TIMEOUT_MS` (1500) |
| Filters | `RADAR_MIN_RANGE_MM`, `RADAR_CONFIRM_FRAMES`, `RADAR_NEAR_MM` (1200), `RADAR_NEAR_CONFIRM_FRAMES`, `RADAR_KIN_WINDOW_MS` (1000), `RADAR_GHOST_RATE_CMS`, `RADAR_GHOST_DOPPLER_MAX_CMS` (8), `RADAR_TRACK_GATE_MM` (1200), `RADAR_HOLDER_MM` (600), and the four sensitivity mode rows |
| Merging | `RADAR_MERGE_MIN_MM` / `FRAC` / `MAX_MM` (600 mm, 0.25 x range, 1200 mm), `RADAR_SHADOW_DEG` (6), `RADAR_SHADOW_RANGE_MM` (1500) |
| Behaviour | `PULSE_PERIOD_MS` (1000), `WAVE_TRAVEL_MS` (367), `BLIP_FADE_MS` (933) |
| Defaults | `DEFAULT_RANGE_IDX`, `DEFAULT_VOLUME`, `DEFAULT_BRIGHT`, `DEFAULT_SENS_IDX` |
| Debug | `RADAR_LOG_RAW` |

Before you change a filter, replay the recorded logs (below) and compare with the baselines. Keep MED
identical unless you mean to change it, and don't make the filters so strict that still people vanish.

### Recording RAW radar logs

Build with `-DRADAR_LOG_RAW=1` (for example by adding it to `build_flags` in `platformio.ini`), flash,
and save the serial output to a file. Each radar frame prints one line:

```
RAW 916007 | -64,375,-32,360 | -1016,754,0,360 | -
```

That is the time in ms, then three slots as `x,y,speed,res` (mm, mm, cm/s, resolution), with `-` for
an empty slot. The tools ignore every line that doesn't start with `RAW `, so the normal status lines
can stay in the file.

Recorded logs in [tools/radar_replay/](../tools/radar_replay/):

| Log | Contents |
|---|---|
| `empty_room_log.txt` | 508 frames (about 45 s). The replay baseline. |
| `desk_24min_log.txt` | About 24 min of real frames with people at 0.9-3 m. The detection score baseline. |
| `in_case_empty_log.txt` | About 29 s with the radar in the case and nobody in front of it. |

The scene and renderer make no Arduino calls, so these tools build with any C++17 compiler (`g++`
shown). On Windows the outputs are `.exe` files.

### Radar replay

Replays a log through the real scene filters and reports when a contact is shown:

```sh
g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/replay.cpp src/scene.cpp -o replay
./replay tools/radar_replay/empty_room_log.txt
```

It prints a line each time the shown state changes, then a summary such as
`frames 508, contact shown in 376 (74%)` and a histogram of frames showing 0/1/2/3 dots. It runs at
the default sensitivity (MED).

| Log | Baseline at MED |
|---|---|
| `empty_room_log.txt` | Contact shown in 376 of 508 frames (74%) |
| `in_case_empty_log.txt` | Contact shown in 0 of 317 frames (0%) |

### Detection score

Asks a different question: when the radar really reported someone at 0.9 m or more, did the screen
draw them? It checks once per 1 s pulse and measures how long a new person takes to appear.

```sh
g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/score.cpp src/scene.cpp -o score
./score tools/radar_replay/desk_24min_log.txt 1
```

The last argument is the sensitivity: 0 LOW, 1 MED, 2 HIGH, 3 EXTRA HIGH. Output looks like
`radar far target in N pulses, shown in M (P%); E episodes, K got a blip, avg delay D s`.

Baselines on `desk_24min_log.txt`:

| Sensitivity | Pulses shown | Average delay |
|---|---|---|
| LOW (0) | 308 of 358 (86%) | 0.8 s |
| MED (1) | 320 of 358 (89%) | 0.6 s |
| HIGH (2) | 322 of 358 (89%) | 0.7 s |
| EXTRA HIGH (3) | 322 of 358 (89%) | 0.8 s |

Filter changes shouldn't lower the MED score.

### Screen preview

Runs the real renderer and scene on simulated radar data and writes 320 x 240 PPM images:

```sh
g++ -O2 -std=c++17 -Iinclude -Isrc tools/host_preview/preview.cpp src/renderer.cpp src/scene.cpp -o preview
mkdir -p out && ./preview out/
```

The argument is the output folder (default: current folder). It must already exist: `preview` doesn't create it. It writes `still_splash.ppm`,
`still_noradar.ppm`, and `f_0000.ppm` onwards: 6 s of animation at 25 fps with two moving targets, a
third appearing after 3 s, and a `SENSITIVITY: MED` toast at 2 s.

### Font generator

```sh
python3 tools/gen_font.py > src/font_data.h
```

Regenerates the anti-aliased 4-bit DejaVu Sans Mono Bold fonts (11 px and 20 px, ASCII 32-126). It
needs Pillow and reads the font from `/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf`; on
other systems, change `FONT_PATH` in the script.

### Case parameters

[case/case.py](../case/case.py) is a [build123d](https://github.com/gumyr/build123d) script. Every
dimension is a named constant at the top. Useful ones:

| Parameter | Default | What it sets |
|---|---|---|
| `IW`, `ID` | 56.0, 74.0 mm | Inside width and depth |
| `WALL`, `FLOOR`, `LID` | 2.4 mm | Side/rear wall, floor and lid thickness |
| `FRONT` | 3.8 mm | Front wall: the radar window, about lambda/2 at 24 GHz in PLA/PETG |
| `P_REAR`, `P_FRONT` | (20.0, 34.6), (57.0, 46.2) | Two (y, z) points the lid underside passes through: clearance over the ESP32 jumpers and over the radar cable plug |
| `L_STANDOFF` | 6.0 mm | Screen PCB back to standoff tip. Measure yours. |
| `L_STACK` | 4.1 mm | Screen glass front to PCB back |
| `SHIM` | 0.5 mm | M2 washer stack between each screen standoff and its bar |
| `R_FACE` | `ID - 6.2` | Radar antenna face position (a lambda/2 air gap to the front wall) |
| `CORNER_R`, `ENGRAVE` | 7.0, 0.6 mm | Corner radius and engraving depth |

Run it with:

```sh
python case/case.py           # checks fits, writes case/print/box.stl and case/print/lid.stl
python case/case.py --parts   # also writes case/out/box.stl, case/out/lid.stl (assembled) and case/out/parts.stl
```

Before writing the STLs it builds envelope blocks for every component (ESP32 and its battery plug,
jumper rows, USB ports, LCD and standoffs, radar and its cable plug, switch) and checks that nothing
collides with the case or with each other, the lid screw paths are clear, each insert boss is thick
enough, the screen can slide in under its bars, the radar can drop in from above and nothing sits in
front of its antennas. It prints `checks: all clear` or a list of problems. Keep the design a plain box
with heat-set inserts and screws.

### Documentation images

Everything in `docs/images/` except the two photos is generated. You need Python with Pillow, `g++`, `ffmpeg`
and Blender 5:

```sh
python tools/make_images.py screens                          # screen stills and the GIF
blender -b --factory-startup -P case/render.py               # 3D renders (one shot: add -- hero)
python tools/make_images.py finish                           # numbers the exploded view, converts to JPEG
python tools/make_diagrams.py                                # SVG diagrams
```

`make_diagrams.py` reads the pins from `config.h` and stops if the wiring diagram no longer matches. The board,
radar, amp and speaker in the renders are simplified models.

---

## 11. Credits and license

- Radar: HLK-LD2450 by Hi-Link. Its mounting orientation follows Hi-Link's datasheet.
- Fonts: bitmaps generated from DejaVu Sans Mono Bold (DejaVu fonts license).
- Built on the Arduino core for ESP32 and ESP-IDF via the pioarduino PlatformIO platform.
- Case modelled with build123d.

The project is released under the MIT License. See [LICENSE](../LICENSE).
