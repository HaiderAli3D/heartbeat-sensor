#include "audio.h"

#include <Arduino.h>
#include <ESP_I2S.h>
#include <math.h>
#include <string.h>

#include "config.h"

static const uint32_t SR = 16000;  // sample rate, Hz
static const int VOICES = 6;
static const int BLOCK = 128;      // samples per write

struct Voice {
  uint32_t phase, inc;   // phase accumulator, Q32
  int32_t amp;           // Q15
  uint32_t decay;        // per-sample multiplier, Q16
  uint32_t delay;        // samples before start
  uint32_t left;         // samples remaining
};

struct Cmd { uint8_t sfx; uint16_t param; };

static I2SClass sI2S;
static QueueHandle_t sQueue;
static Voice sVoices[VOICES];
static volatile uint8_t sVolume = DEFAULT_VOLUME;
static int16_t sSine[256];

static uint32_t decayFor(float tauMs) {
  return (uint32_t)(expf(-1000.0f / (tauMs * SR)) * 65536.0f);
}

static void startVoice(float hz, float amp, float tauMs, float lenMs, float delayMs) {
  for (auto& v : sVoices) {
    if (v.left == 0) {
      v.phase = 0;
      v.inc = (uint32_t)(hz * 4294967296.0 / SR);
      v.amp = (int32_t)(amp * 32767);
      v.decay = decayFor(tauMs);
      v.delay = (uint32_t)(delayMs * SR / 1000);
      v.left = (uint32_t)(lenMs * SR / 1000) + v.delay;
      return;
    }
  }
}

static void trigger(const Cmd& c) {
  switch (c.sfx) {
    case SFX_PING:  // soft sonar-style ping with a lower body
      startVoice(1180, 0.55f, 70, 320, 0);
      startVoice(2360, 0.18f, 35, 160, 0);
      startVoice(590, 0.25f, 90, 300, 0);
      break;
    case SFX_CONTACT: {  // short double blip, pitch rises as the contact gets closer
      float d = c.param > 0 ? c.param : 3000;
      float hz = 2600.0f - (d / 6000.0f) * 1400.0f;
      if (hz < 1100) hz = 1100;
      startVoice(hz, 0.45f, 14, 45, 0);
      startVoice(hz, 0.35f, 14, 45, 70);
      break;
    }
    case SFX_CLICK:
      startVoice(1500, 0.35f, 8, 25, 0);
      break;
    case SFX_BOOT:
      startVoice(880, 0.4f, 60, 180, 0);
      startVoice(1320, 0.4f, 60, 180, 140);
      startVoice(1760, 0.4f, 90, 300, 280);
      break;
  }
}

static void audioTask(void*) {
  int16_t out[BLOCK * 2];
  bool wasActive = false;
  for (;;) {
    bool active = false;
    for (auto& v : sVoices) active |= v.left > 0;
    if (!active && wasActive) {
      // Push silence through the DMA buffers so the amp never repeats a stale block.
      memset(out, 0, sizeof(out));
      for (int i = 0; i < 12; i++) sI2S.write((uint8_t*)out, sizeof(out));
    }
    wasActive = active;
    Cmd c;
    // Idle: sleep until a sound is requested. Busy: just drain new requests.
    if (xQueueReceive(sQueue, &c, active ? 0 : portMAX_DELAY) == pdTRUE) {
      do { trigger(c); } while (xQueueReceive(sQueue, &c, 0) == pdTRUE);
    }
    const int32_t volQ8 = sVolume == 0 ? 0 : (sVolume == 1 ? 70 : 170);
    for (int i = 0; i < BLOCK; i++) {
      int32_t mix = 0;
      for (auto& v : sVoices) {
        if (!v.left) continue;
        v.left--;
        if (v.delay) { v.delay--; continue; }
        mix += (sSine[v.phase >> 24] * v.amp) >> 15;
        v.phase += v.inc;
        v.amp = (int32_t)(((int64_t)v.amp * v.decay) >> 16);
      }
      mix = (mix * volQ8) >> 8;
      if (mix > 32767) mix = 32767;
      if (mix < -32768) mix = -32768;
      out[2 * i] = out[2 * i + 1] = (int16_t)mix;
    }
    sI2S.write((uint8_t*)out, sizeof(out));
  }
}

bool Audio::begin() {
  for (int i = 0; i < 256; i++) sSine[i] = (int16_t)(sinf(i * 6.2831853f / 256.0f) * 32767.0f);
  sI2S.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
  if (!sI2S.begin(I2S_MODE_STD, SR, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return false;
  sQueue = xQueueCreate(8, sizeof(Cmd));
  xTaskCreate(audioTask, "audio", 4096, nullptr, 5, nullptr);
  return true;
}

void Audio::setVolume(uint8_t level) { sVolume = level > 2 ? 2 : level; }

void Audio::play(Sfx s, uint16_t param) {
  if (!sQueue || sVolume == 0) return;
  Cmd c{(uint8_t)s, param};
  xQueueSend(sQueue, &c, 0);
}
