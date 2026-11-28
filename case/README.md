# Heartbeat Sensor case

A wedge-shaped box and a sloped lid: `print/box.stl` (prints open side up) and `print/lid.stl` (prints top face down; the two screen bars print as bridges). No supports. Use PLA or PETG, not metal- or carbon-filled filament, which blocks the radar.

Outside size: 60.8 × 80.2 mm, 30 mm tall at the rear (your end), rising at 17° to 55 mm at the radar end.

## Hardware
| Qty | Part | For |
|---|---|---|
| 4 | M3 heat-set inserts (4.6 mm OD × 5.7 mm) + M3 × 8 screws | Lid to box |
| 2 | M2 heat-set inserts (3.6 mm OD × 3 mm) + M2 × 5 screws | ESP32. Its holes are 2.0 mm, so M3 won't fit. |
| 4 | Screws for the screen's standoffs (M2 × 6 if they're M2) | Screen, through the two bars under the lid |
| 1 | 6 × 6 mm tactile switch, 7 mm tall | Button (optional) |

## Assembly
1. **Inserts:** melt the 4 M3 inserts into the corner posts and the 2 M2 inserts into the ESP32 posts.
2. **ESP32:**
   - Lay it chips down with the USB-C ports at the rear opening. The USB end rests on two small pins.
   - Fit 2 × M2 × 5 screws at the far end.
   - Plug in the jumpers.
3. **Radar:**
   - Slide it down the two front grooves, antennas facing the front wall and socket end up.
   - Plug in its cable.
4. **Screen:**
   - Put the lid upside down. Slide the screen in from the side, face down, between the lid and the two bars, with its standoffs under the bars.
   - Screw through the bars into the standoffs. This pulls it onto the bars and leaves the glass about 0.8 mm under the window. A strip of foam tape round the window closes the gap neatly.
   - The bars are set for 6 mm standoffs. If yours differ, change `L_STANDOFF` in `case.py` and rerun it.
5. **Button:** push the switch into the pocket under the lid's 4 mm hole and wire it to GPIO2 and GND.
6. **Lid:** plug in the screen cable, set the lid on and fit 4 × M3 × 8 screws.

To change the case, edit the numbers at the top of `case.py` and run `python case.py` (needs build123d). It checks every part for collisions, screw paths and radar clearance before writing `print/`.
