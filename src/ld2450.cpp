#include "ld2450.h"

static const uint8_t HDR[4] = {0xAA, 0xFF, 0x03, 0x00};

static int16_t decodeSM(uint8_t lo, uint8_t hi) {
  int16_t v = (int16_t)(((hi & 0x7F) << 8) | lo);
  return (hi & 0x80) ? v : (int16_t)-v;
}

void LD2450::sendCommand(uint16_t cmd, const uint8_t* value, uint8_t valueLen) {
  // FD FC FB FA | len (2) | cmd (2) | value | 04 03 02 01
  uint8_t pkt[48];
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
  configure();
  while (port_->available()) port_->read();
}

bool LD2450::command(uint16_t cmd, const uint8_t* value, uint8_t valueLen, uint8_t* out,
                     uint8_t outMax, uint8_t* outLen, uint32_t timeoutMs) {
  // ACK: FD FC FB FA | len (2) | cmd|0x0100 (2) | status (2) | data | 04 03 02 01
  static const uint8_t AH[4] = {0xFD, 0xFC, 0xFB, 0xFA};
  while (port_->available()) port_->read();
  sendCommand(cmd, value, valueLen);
  uint8_t b[64];
  uint16_t n = 0, need = 0;
  const uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    if (!port_->available()) { delay(1); continue; }
    const uint8_t c = (uint8_t)port_->read();
    if (n < 4) {
      if (c == AH[n]) b[n++] = c;
      else n = (c == AH[0]) ? (b[0] = c, 1) : 0;
      continue;
    }
    b[n++] = c;
    if (n == 6) {
      const uint16_t len = b[4] | (b[5] << 8);
      need = 6 + len + 4;
      if (len < 4 || need > sizeof(b)) { n = 0; need = 0; }
      continue;
    }
    if (need && n == need) {
      const uint16_t ack = b[6] | (b[7] << 8);
      const uint16_t status = b[8] | (b[9] << 8);
      if (ack != (cmd | 0x0100)) { n = 0; need = 0; continue; }  // reply to something else
      const uint8_t dl = (uint8_t)(need - 14);
      if (out) {
        const uint8_t k = dl < outMax ? dl : outMax;
        memcpy(out, b + 10, k);
        if (outLen) *outLen = k;
      }
      return status == 0;
    }
  }
  return false;
}

// Reads the radar's stored settings, prints them, and puts it in multi-target mode.
void LD2450::configure() {
  uint8_t r[40], rl = 0;
  const uint8_t enableVal[2] = {0x01, 0x00};
  bool cfg = false;
  for (int attempt = 0; attempt < 3 && !cfg; attempt++) {
    cfg = command(0x00FF, enableVal, 2, r, sizeof r, &rl);
    if (!cfg) delay(100);
  }
  if (!cfg) {
    Serial.println("[radar] no reply to config commands: check the ESP TX (GPIO3) -> radar RX wire");
    return;
  }
  if (command(0x00A0, nullptr, 0, r, sizeof r, &rl) && rl >= 8) {
    const uint16_t major = r[2] | (r[3] << 8);
    const uint32_t minor = r[4] | (r[5] << 8) | ((uint32_t)r[6] << 16) | ((uint32_t)r[7] << 24);
    Serial.printf("[radar] firmware V%u.%02X.%08lX\n", major >> 8, major & 0xFF, (unsigned long)minor);
  } else {
    Serial.println("[radar] firmware version: no reply");
  }
  uint16_t mode = 0;
  if (command(0x0091, nullptr, 0, r, sizeof r, &rl) && rl >= 2) mode = r[0] | (r[1] << 8);
  Serial.printf("[radar] tracking mode: %s (%u)\n", mode == 1 ? "SINGLE" : mode == 2 ? "multi" : "?", mode);
  if (command(0x00C1, nullptr, 0, r, sizeof r, &rl) && rl >= 2) {
    const uint16_t type = r[0] | (r[1] << 8);
    Serial.printf("[radar] zone filter: type %u (%s)", type,
                  type == 0 ? "off" : type == 1 ? "ONLY detect zones" : type == 2 ? "IGNORE zones" : "?");
    for (int z = 0; z < 3 && 2 + z * 8 + 8 <= rl; z++) {
      const uint8_t* p = r + 2 + z * 8;
      Serial.printf(" | z%d %d,%d %d,%d", z + 1, (int16_t)(p[0] | (p[1] << 8)), (int16_t)(p[2] | (p[3] << 8)),
                    (int16_t)(p[4] | (p[5] << 8)), (int16_t)(p[6] | (p[7] << 8)));
    }
    Serial.println();
  } else {
    Serial.println("[radar] zone filter: no reply");
  }
  if (mode != 2) {
    const bool ok = command(0x0090);
    uint16_t now = 0;
    if (command(0x0091, nullptr, 0, r, sizeof r, &rl) && rl >= 2) now = r[0] | (r[1] << 8);
    Serial.printf("[radar] set multi-target: %s, mode now %u\n", ok ? "ok" : "FAILED", now);
  }
  command(0x00FE);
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
