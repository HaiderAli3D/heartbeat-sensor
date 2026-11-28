#include "ld2450.h"

static const uint8_t HDR[4] = {0xAA, 0xFF, 0x03, 0x00};

static int16_t decodeSM(uint8_t lo, uint8_t hi) {
  int16_t v = (int16_t)(((hi & 0x7F) << 8) | lo);
  return (hi & 0x80) ? v : (int16_t)-v;
}

void LD2450::sendCommand(uint16_t cmd, const uint8_t* value, uint8_t valueLen) {
  // FD FC FB FA | len (2) | cmd (2) | value | 04 03 02 01
  uint8_t pkt[24];
  uint8_t n = 0;
  pkt[n++] = 0xFD; pkt[n++] = 0xFC; pkt[n++] = 0xFB; pkt[n++] = 0xFA;
  uint16_t len = 2 + valueLen;
  pkt[n++] = len & 0xFF; pkt[n++] = len >> 8;
  pkt[n++] = cmd & 0xFF; pkt[n++] = cmd >> 8;
  for (uint8_t i = 0; i < valueLen; i++) pkt[n++] = value[i];
  pkt[n++] = 0x04; pkt[n++] = 0x03; pkt[n++] = 0x02; pkt[n++] = 0x01;
  port_->write(pkt, n);
  port_->flush();
}

void LD2450::begin(HardwareSerial& port, int rxPin, int txPin, uint32_t baud) {
  port_ = &port;
  port_->setRxBufferSize(1024);
  port_->begin(baud, SERIAL_8N1, rxPin, txPin);
  delay(50);
  // Make sure the radar reports up to three people (multi-target mode).
  // Harmless if it already is. Replies are ignored by the frame parser.
  const uint8_t enableVal[2] = {0x01, 0x00};
  sendCommand(0x00FF, enableVal, 2);  // enter config mode
  delay(120);
  sendCommand(0x0090, nullptr, 0);    // multi-target tracking
  delay(120);
  sendCommand(0x00FE, nullptr, 0);    // leave config mode
  delay(50);
  while (port_->available()) port_->read();
}

bool LD2450::poll() {
  bool got = false;
  while (port_ && port_->available()) {
    uint8_t b = (uint8_t)port_->read();
    if (len_ < 4) {
      // Hunt for the header byte by byte.
      if (b == HDR[len_]) buf_[len_++] = b;
      else len_ = (b == HDR[0]) ? (buf_[0] = b, 1) : 0;
      continue;
    }
    buf_[len_++] = b;
    if (len_ == sizeof(buf_)) {
      if (buf_[28] == 0x55 && buf_[29] == 0xCC) { parse(); got = true; }
      len_ = 0;
    }
  }
  return got;
}

void LD2450::parse() {
  for (int i = 0; i < 3; i++) {
    const uint8_t* p = buf_ + 4 + i * 8;
    bool empty = true;
    for (int k = 0; k < 8; k++) if (p[k]) { empty = false; break; }
    RadarTarget& t = targets_[i];
    if (empty) { t = RadarTarget{0, 0, 0, false, 0}; continue; }
    t.x = decodeSM(p[0], p[1]);
    t.y = decodeSM(p[2], p[3]);
    t.speed = decodeSM(p[4], p[5]);
    t.res = (uint16_t)(p[6] | (p[7] << 8));
    t.valid = t.y > 0;
  }
  frames_++;
}
