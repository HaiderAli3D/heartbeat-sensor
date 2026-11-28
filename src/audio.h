// Sound effects through a MAX98357A I2S amplifier. Synthesised on the fly
// (fixed point, no FPU needed) in a background task so drawing never waits.
#pragma once
#include <stdint.h>

enum Sfx : uint8_t { SFX_PING, SFX_CONTACT, SFX_CLICK, SFX_BOOT };

class Audio {
 public:
  bool begin();
  void setVolume(uint8_t level);  // 0 mute, 1 low, 2 high
  // param: for SFX_CONTACT the distance in mm (closer = higher pitch)
  void play(Sfx s, uint16_t param = 0);
};
