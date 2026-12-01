// Sensor behaviour: target smoothing, the pulse/scan cycle, fading contacts
// and on-screen messages. Platform independent (no Arduino calls), so the
// same logic drives the PC preview.
#pragma once
#include <stdint.h>
#include "ui_state.h"

struct RadarTarget {
  int16_t x;      // mm, left/right of the sensor (+ = right)
  int16_t y;      // mm, distance straight ahead
  int16_t speed;  // cm/s
  bool valid;
  uint16_t res;   // radar's 'distance resolution' field (raw)
};

// Sounds requested by update()
enum SoundEvent : uint8_t { SND_NONE = 0, SND_PING = 1, SND_CONTACT = 2 };

class Scene {
 public:
  void begin(uint32_t now);
  void onRadarFrame(const RadarTarget t[3], uint32_t now);

  // Advances the animation. Returns a bitmask of SoundEvent. When
  // SND_CONTACT is set, contactDistMm() is the distance of that contact.
  uint8_t update(uint32_t now);
  uint16_t contactDistMm() const { return lastContactMm_; }

  void fillUi(UiState& s, uint32_t now) const;
  void toast(const char* msg, uint32_t now);

  uint8_t rangeIdx = 0;
  uint8_t volume = 1;
  static const uint8_t SENS_MODES = 4;
  uint8_t sensIdx = 1;  // 0 = low, 1 = medium, 2 = high, 3 = extra high (filter strength)

 private:
  static const int HIST = 16;  // ~1.4 s of radar frames (the LD2450 sends ~11 per second)
  struct Track {
    float x, y;
    bool valid;          // radar is currently reporting this slot
    bool confirmed;      // passed the filters
    bool duplicate;      // same person as a stronger track (the radar split it): not drawn
    uint8_t hits;        // consecutive plausible frames
    uint32_t lastSeen;
    uint8_t histLen, histHead;
    uint32_t histT[HIST];
    float histR[HIST];   // range, mm
    int16_t histV[HIST]; // radar's own (Doppler) speed, cm/s
  };
  static void resetTrack(Track& t);
  void updateTrack(Track& tr, float x, float y, int16_t speed, uint32_t now, int confirm, int nearConfirm,
                   int ghostRateCms);
  static bool kinematicsOk(Track& t, uint32_t now, int ghostRateCms);
  void markDuplicates();
  struct BlipT { int16_t x, y; uint32_t born; };

  Track tracks_[3] = {};
  BlipT blips_[MAX_BLIPS] = {};
  uint8_t blipCount_ = 0;
  uint32_t pulseStart_ = 0;
  uint8_t revealed_ = 0;     // bit per track, reset every pulse
  uint32_t lastFrame_ = 0;
  bool everFrame_ = false;
  uint16_t lastContactMm_ = 0;
  const char* toast_ = nullptr;
  uint32_t toastAt_ = 0;

  bool project(const Track& t, int16_t& sx, int16_t& sy, int& rpx, uint32_t& distMm) const;
  void addBlip(int16_t x, int16_t y, uint32_t now);
};
