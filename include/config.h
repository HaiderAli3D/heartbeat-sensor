// =====================================================================
//  Heartbeat Sensor: build configuration
//  Board: Waveshare ESP32-C5-WIFI6-KIT (same pinout as Espressif's ESP32-C5-DevKitC-1)
//  Power: 5 V USB-C into the board. Its 5V pin feeds the radar and the amp.
//  Everything you might need to change lives in this file.
// =====================================================================
#pragma once

// ---------------------------------------------------------------------
//  Pin map (GPIO numbers as printed next to the header pins)
//  Matches the circuit diagram and wiring table in the build guide.
//  Avoided on purpose: GPIO7/25/26/27/28 (boot straps, 27 = RGB LED),
//  GPIO11/12 (UART0 serial log), GPIO13/14 (native USB), GPIO15 (PSRAM),
//  GPIO6: on the Waveshare kit it is tied (R39, 0 ohm) to the battery-sense
//  divider with a 100 nF capacitor, so it can't carry fast signals like SPI SCK.
// ---------------------------------------------------------------------
// 2.0" ST7789V SPI LCD (240x320). SCK is on the right header, the rest on the left (J1).
#define PIN_LCD_SCK   24   // LCD "CLK" / "SCL"   (J3-4, right header, 4th pin from the top)
#define PIN_LCD_MOSI   8   // LCD "DIN" / "SDA"   (J1-9)
#define PIN_LCD_CS     9   // LCD "CS"            (J1-10)
#define PIN_LCD_DC    10   // LCD "DC"            (J1-11)
#define PIN_LCD_RST   -1   // LCD "RST" is wired to the board's RST pin (J1-2), so no GPIO
#define PIN_LCD_BL     1   // LCD "BL" backlight, PWM dimmed (J1-6)

// HLK-LD2450 radar (UART1). The radar's TX goes to the ESP32's RX.
#define PIN_RADAR_RX   0   // ESP32 receives on GPIO0  <- radar "TX"  (J1-5)
#define PIN_RADAR_TX   3   // ESP32 transmits on GPIO3 -> radar "RX"  (J1-4)

// MAX98357A I2S amplifier. All on the right header (J3).
#define PIN_I2S_BCLK   4   // amp "BCLK"  (J3-8)
#define PIN_I2S_LRC    5   // amp "LRC"   (J3-9)
#define PIN_I2S_DOUT  23   // amp "DIN"   (J3-5)

// User button (to GND, internal pull-up)
#define PIN_BUTTON     2   // (J1-3)

// ---------------------------------------------------------------------
//  Display
// ---------------------------------------------------------------------
#define LCD_SPI_HZ 40000000  // drop to 26666666 or 20000000 if you see speckles with long wires
#define LCD_INVERT_COLORS 1   // IPS ST7789 panels need this; set 0 if colours look like a photo negative
#define LCD_BGR           0   // set 1 if red and blue are swapped (blips look blue)
#define LCD_SWAP_XY       1   // landscape
#define LCD_MIRROR_X      1   // with LCD_MIRROR_Y: flip these two together to rotate the picture 180 degrees
#define LCD_MIRROR_Y      0
#define LCD_BL_ACTIVE_HIGH 1  // backlight on when BL pin is high

// ---------------------------------------------------------------------
//  Radar
// ---------------------------------------------------------------------
#define RADAR_BAUD        256000
#define RADAR_FLIP_X      0     // set 1 if targets appear mirrored left/right
#define RADAR_FOV_DEG     60    // half-angle drawn on screen (LD2450 covers about +/-60 degrees)
#define RADAR_TIMEOUT_MS  1500  // "NO RADAR" warning if no valid frame for this long
// False-contact filters (see Scene::onRadarFrame)
#define RADAR_MIN_RANGE_MM     500   // ignore anything closer: the holder's hands and body
#define RADAR_CONFIRM_FRAMES   5     // frames in a row (~0.45 s) before a contact is shown
#define RADAR_NEAR_MM          1200  // closer than this (where the holder's own reflections sit)...
#define RADAR_NEAR_CONFIRM_FRAMES 10 // ...needs this many frames (~0.9 s) instead
#define RADAR_KIN_WINDOW_MS    1000  // window for the range-vs-Doppler check
#define RADAR_GHOST_RATE_CMS   50    // a contact sliding in range faster than this...
#define RADAR_GHOST_DOPPLER_MAX_CMS 8  // ...while its Doppler speed never exceeds this is a ghost
#define RADAR_TRACK_GATE_MM    1200  // a radar target this close to a track continues it (else: new track)
#define RADAR_HOLDER_MM        600   // tracks closer than this (the holder, seen through the radar's back)
                                     // never hide other contacts as "duplicates"
// Sensitivity modes (short press). MEDIUM uses the four values above; LOW is
// stricter (fewer ghosts, slower to show people), HIGH shows people faster and
// closer but lets more false contacts through.
#define RADAR_SENS_LOW_MIN_RANGE_MM      700
#define RADAR_SENS_LOW_CONFIRM_FRAMES    8
#define RADAR_SENS_LOW_NEAR_CONFIRM      14
#define RADAR_SENS_LOW_GHOST_RATE_CMS    40
#define RADAR_SENS_HIGH_MIN_RANGE_MM     350
#define RADAR_SENS_HIGH_CONFIRM_FRAMES   3
#define RADAR_SENS_HIGH_NEAR_CONFIRM     6
#define RADAR_SENS_HIGH_GHOST_RATE_CMS   70
// EXTRA HIGH: shows almost everything the radar reports, quickly. Expect ghosts.
#define RADAR_SENS_XHIGH_MIN_RANGE_MM    250
#define RADAR_SENS_XHIGH_CONFIRM_FRAMES  2
#define RADAR_SENS_XHIGH_NEAR_CONFIRM    3
#define RADAR_SENS_XHIGH_GHOST_RATE_CMS  100
// One person split into two dots: merge contacts closer than this to each other
#define RADAR_MERGE_MIN_MM     600   // merge radius up close...
#define RADAR_MERGE_FRAC       0.25f // ...growing with distance (25% of range: 1 m at 4 m)...
#define RADAR_MERGE_MAX_MM     1200  // ...up to this
#define RADAR_SHADOW_DEG       6     // also merge a contact directly behind another (a reflection)
#define RADAR_SHADOW_RANGE_MM  1500  // within this extra distance
#ifndef RADAR_LOG_RAW
#define RADAR_LOG_RAW     0     // 1 = print every radar frame on serial (for tuning the filters)
#endif

// ---------------------------------------------------------------------
//  Behaviour
// ---------------------------------------------------------------------
#define PULSE_PERIOD_MS   1000  // time between scans (the "heartbeat")
#define WAVE_TRAVEL_MS    367   // time for the scan wave to sweep from you to max range
#define BLIP_FADE_MS      933   // how long a contact stays visible after the wave passes it
#define DEFAULT_RANGE_IDX 0     // 0 = 6 m, 1 = 4 m, 2 = 2 m
#define DEFAULT_VOLUME    1     // 0 = mute, 1 = low, 2 = high
#define DEFAULT_BRIGHT    0     // 0 = 100%, 1 = 60%, 2 = 30%
#define DEFAULT_SENS_IDX  1     // 0 = low, 1 = medium, 2 = high, 3 = extra high
