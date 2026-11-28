// Everything the renderer needs to draw one frame. Platform independent.
#pragma once
#include <stdint.h>

// Screen geometry (landscape)
static const int SCREEN_W = 320;
static const int SCREEN_H = 240;
static const int STATUS_H = 44;    // status bar height
static const int APEX_X   = 160;   // where "you" are: bottom centre of the scan fan
static const int APEX_Y   = 228;
static const int FAN_R    = 176;   // fan radius in px (= max range)
static const int WAVE_TAIL = 70;   // length of the glow trailing the scan wave, px

static const int MAX_BLIPS = 12;

struct Blip {
  int16_t x, y;   // screen position, px
  uint8_t a;      // brightness 0..255 (fades out)
};

enum UiMode : uint8_t { UI_SPLASH = 0, UI_RUN = 1 };

struct UiState {
  UiMode   mode = UI_SPLASH;
  uint32_t now = 0;            // ms, used for blinking
  int16_t  waveR = -1;         // scan wave front radius in px, -1 = no wave
  uint8_t  blipCount = 0;
  Blip     blips[MAX_BLIPS];
  int8_t   contacts = -1;      // tracked people in range, -1 = unknown
  bool     radarOk = false;
  uint8_t  rangeIdx = 0;       // 0 = 6 m, 1 = 4 m, 2 = 2 m
  uint8_t  volume = 1;         // 0 mute, 1 low, 2 high
  const char* toast = nullptr; // short message shown near the bottom
  uint8_t  toastA = 0;         // toast opacity
  uint8_t  splashProgress = 0; // 0..100
};

static const uint16_t RANGE_MM[3] = {6000, 4000, 2000};
