# Case and assembly

<img src="../docs/images/exploded.jpg" alt="Exploded view with twelve numbered parts" width="700">

A wedge-shaped box and a sloped lid, held together with screws and heat-set inserts. It is 60.8 x 80.2 mm,
30 mm tall at your end, and rises at 17° to 55 mm at the radar end.

| Front: radar window | Rear: USB-C ports |
|---|---|
| ![Render of the front with the framed radar window](../docs/images/front.jpg) | ![Render of the rear with two USB-C ports](../docs/images/rear.jpg) |

Looking at the rear, the **UART** port is on the left and the **USB** port is on the right. Either one powers
the device. Use UART to flash it or read the serial log.

## Print

| File | Orientation |
|---|---|
| [print/box.stl](print/box.stl) | Open side up |
| [print/lid.stl](print/lid.stl) | Top face down (already flipped) |

- Use **PLA or PETG**. Metal- or carbon-filled filament blocks the radar.
- **No supports.** The two screen bars on the lid print as bridges.
- Don't scale the model. The front wall is 3.8 mm thick on purpose, so the radar can see through it.
- Print the front wall solid if you can: use 100% infill, or enough walls to fill 3.8 mm.

## Hardware

Numbers match the exploded view.

| No. | Qty | Part | Holds |
|---|---|---|---|
| 1 | 4 | M3 x 8 screws | Lid |
| 11 | 4 | M3 heat-set inserts, 4.6 mm OD x 5.7 mm | Lid |
| 7 | 2 | M2 x 5 screws | ESP32 board (its holes are 2.0 mm, so M3 won't fit) |
| 11 | 2 | M2 heat-set inserts, 3.6 mm OD x 3 mm | ESP32 board |
| 5 | 4 | Screws for the screen's standoffs (M2 x 6 if they are M2) | Screen |
| - | 8 | M2 washers, about 0.3 mm thick: two under each standoff, for a stack of about 0.5 mm | Screen |
| - | - | Foam tape | Amp and speaker |
| - | - | Hot glue | Button |

## Assembly

[Wire everything up and test it on the bench](../docs/BUILD_GUIDE.md#5-test-it-on-the-bench) first. Then note
or photograph the wiring, and unplug the jumpers from the modules and the board. Wires are left out of these pictures to keep them clear.

### Step 1: Heat-set inserts

<img src="../docs/images/step-1.jpg" alt="Four M3 inserts going into the corner posts and two M2 inserts into the floor posts" width="620">

- Melt the four **M3** inserts into the corner posts. Those holes tilt with the slope of the lid.
- Melt the two **M2** inserts into the short posts on the floor at the radar end.
- Stop when each insert is flush with the plastic, and let it cool before you go on.

### Step 2: ESP32 board

<img src="../docs/images/step-2.jpg" alt="The ESP32 board going into the box chips down, with two screws above it" width="620">

- Lower the board in **chips down, header pins up**, with the USB-C ports in the rear opening. That end rests
  on two small pins.
- Fit the two M2 x 5 screws at the radar end.
- Plug all the jumpers into the board now and leave their other ends loose. Each later step connects its own
  module. The board is upside down, so go by the labels printed next to the pins.

### Step 3: Radar

<img src="../docs/images/step-3.jpg" alt="The radar board sliding down two grooves at the front of the box, socket at the top" width="620">

- Slide it down the two grooves with the **antennas facing the front wall** and the **socket at the top**.
- Connect its cable. It needs no screws.
- Leave it upright. Hi-Link's datasheet specifies this orientation (Fig. 6).

### Step 4: Amp and speaker

<img src="../docs/images/step-4.jpg" alt="The speaker going down one side of the ESP32 board and the amplifier down the other" width="620">

- Connect both. They have no mounts: put one on each side of the ESP32 board and hold them to the
  walls with foam tape.
- The picture shows a 20 mm speaker and a 19 x 18 mm amp board. Check that yours fit before you stick them down.
- Keep them, and their wires, out from between the radar and the front wall, and make sure no bare metal
  touches the board's pins.

### Step 5: Screen

<img src="../docs/images/step-5.jpg" alt="The lid upside down with the screen sliding in from the side under two bars, and four screws above" width="620">

- Turn the lid upside down. Slide the screen in from the side, **face down**, between the lid and the two bars.
- **Check which way round it goes**, because it also fits upside down. The row of pins (VCC to BL) goes beside the
  bar nearest the button, and the white cable socket faces the USB end.
- Slip a 0.5 mm stack of M2 washers between each standoff and its bar.
- Screw through the bars into the standoffs.
- The glass sits about 0.3 mm below the window (about 0.8 mm without the washers).

The bars are set for 6 mm standoffs. If yours differ, change `L_STANDOFF` in [case.py](case.py) and
regenerate the lid.

### Step 6: Button

<img src="../docs/images/step-6.jpg" alt="The tactile switch going into its square pocket under the lid" width="620">

- The switch should already have its two wires, one for GPIO2 and one for GND.
- Push it into its pocket, with the plunger through the 4 mm hole.
- Nothing else holds it, so fix it from behind with a little hot glue. Keep the glue off the plunger.

### Step 7: Close it up

<img src="../docs/images/step-7.jpg" alt="The lid with the screen fitted going onto the box, with four screws above" width="620">

- Connect the screen and button, then tuck the wires in at the sides, clear of the radar.
- Set the lid on and fit the four M3 x 8 screws.
- Power it on and check that the boot screen appears and the button clicks through its settings.

## Change the design

The case is a [build123d](https://github.com/gumyr/build123d) script. Edit the numbers at the top of
[case.py](case.py), then run:

```sh
pip install build123d
python case/case.py           # checks the fit, writes print/box.stl and print/lid.stl
python case/case.py --parts   # also writes the assembled STLs in out/ that the renders use
```

It checks for collisions, blocked screws and anything in front of the radar, then prints `checks: all clear`
or a list of problems. It writes the STLs either way, so read that line before you print.

To redo the pictures, see [Documentation images](../docs/BUILD_GUIDE.md#documentation-images).
