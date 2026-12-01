// Hi-Link HLK-LD2450 24 GHz radar: UART frame parser.
// Data frame (30 bytes): AA FF 03 00 | 3 x 8-byte target | 55 CC
// Target: x (int16), y (int16), speed (int16), distance resolution (uint16),
// little endian, sign-magnitude where the top bit set means positive.
#pragma once
#include <Arduino.h>
#include "scene.h"

class LD2450 {
 public:
  void begin(HardwareSerial& port, int rxPin, int txPin, uint32_t baud);
  // Reads available bytes. Returns true when a complete new frame arrived.
  bool poll();
  const RadarTarget* targets() const { return targets_; }
  uint32_t frameCount() const { return frames_; }

 private:
  HardwareSerial* port_ = nullptr;
  uint8_t buf_[30];
  uint8_t len_ = 0;
  RadarTarget targets_[3] = {};
  uint32_t frames_ = 0;
  void sendCommand(uint16_t cmd, const uint8_t* value, uint8_t valueLen);
  // Sends a command and waits for its ACK. On success copies the bytes after
  // the status word into out (up to outMax) and returns true.
  bool command(uint16_t cmd, const uint8_t* value = nullptr, uint8_t valueLen = 0,
               uint8_t* out = nullptr, uint8_t outMax = 0, uint8_t* outLen = nullptr,
               uint32_t timeoutMs = 400);
  void configure();
  void parse();
};
