// =====================================================================
//  Heartbeat Sensor firmware
//  Waveshare ESP32-C5-WIFI6-KIT + HLK-LD2450 radar + 2.0" ST7789 LCD + MAX98357A
//  Power: 3 x AA -> MT3608 boost (5.1 V)
//
//  Controls (one button):
//    short press   cycle sensitivity: low / medium / high / extra high
//    double press  cycle brightness: 100% / 60% / 30%
//    hold (0.7 s)  cycle range: 6 m / 4 m / 2 m
//  Settings are remembered after power off.
// =====================================================================
#include <Arduino.h>
#include <Preferences.h>

#include "audio.h"
#include "config.h"
#include "display.h"
#include "ld2450.h"
#include "renderer.h"
#include "scene.h"

static Display gDisplay;
static Renderer gRenderer;
static Scene gScene;
static LD2450 gRadar;
static Audio gAudio;
static Preferences gPrefs;

static uint8_t gBright = DEFAULT_BRIGHT;
static const uint8_t BRIGHT_LEVELS[3] = {255, 150, 70};
static const char* const SENS_TOAST[Scene::SENS_MODES] = {"SENSITIVITY: LOW", "SENSITIVITY: MED",
                                                         "SENSITIVITY: HIGH", "SENSITIVITY: EXTRA HIGH"};
static const char* const BRIGHT_TOAST[3] = {"BRIGHTNESS: 100%", "BRIGHTNESS: 60%", "BRIGHTNESS: 30%"};
static const char* const RANGE_TOAST[3] = {"RANGE: 6 M", "RANGE: 4 M", "RANGE: 2 M"};

// ---------------------------------------------------------------------
//  Splash screen while the background is precomputed
// ---------------------------------------------------------------------
static void splashProgress(int pct) {
  UiState s;
  s.mode = UI_SPLASH;
  s.now = millis();
  s.splashProgress = (uint8_t)pct;
  gDisplay.drawFrame(gRenderer, s);
}

// ---------------------------------------------------------------------
//  Button: short / double / long press
// ---------------------------------------------------------------------
enum BtnEvent { BTN_NONE, BTN_SHORT, BTN_DOUBLE, BTN_LONG };

static BtnEvent pollButton(uint32_t now) {
  static bool stable = false, lastRaw = false, longFired = false, second = false, pending = false;
  static uint32_t changedAt = 0, pressedAt = 0, pendingUntil = 0;

  bool raw = digitalRead(PIN_BUTTON) == LOW;
  if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
  if (raw != stable && now - changedAt > 25) {  // debounced edge
    stable = raw;
    if (stable) {                                // pressed
      second = pending && now <= pendingUntil;
      pending = false;
      pressedAt = now;
      longFired = false;
    } else if (!longFired) {                     // released
      if (second) { second = false; return BTN_DOUBLE; }
      pending = true;
      pendingUntil = now + 300;
    }
  }
  if (stable && !longFired && now - pressedAt >= 700) {
    longFired = true;
    second = false;
    return BTN_LONG;
  }
  if (pending && !stable && now > pendingUntil) { pending = false; return BTN_SHORT; }
  return BTN_NONE;
}

// ---------------------------------------------------------------------
static void saveSettings() {
  gPrefs.putUChar("range", gScene.rangeIdx);
  gPrefs.putUChar("vol", gScene.volume);
  gPrefs.putUChar("bright", gBright);
  gPrefs.putUChar("sens", gScene.sensIdx);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  gPrefs.begin("hbsensor", false);
  gScene.rangeIdx = gPrefs.getUChar("range", DEFAULT_RANGE_IDX) % 3;
  gScene.volume = gPrefs.getUChar("vol", DEFAULT_VOLUME) % 3;
  gBright = gPrefs.getUChar("bright", DEFAULT_BRIGHT) % 3;
  gScene.sensIdx = gPrefs.getUChar("sens", DEFAULT_SENS_IDX) % Scene::SENS_MODES;

  gDisplay.setBacklight(0);
  if (!gDisplay.begin()) {
    Serial.println("[hbs] display init failed: check LCD wiring");
  }
  splashProgress(0);
  gDisplay.setBacklight(BRIGHT_LEVELS[gBright]);

  if (!gRenderer.begin(splashProgress)) {
    Serial.println("[hbs] out of memory for frame maps");
    for (;;) delay(1000);
  }

  if (!gAudio.begin()) Serial.println("[hbs] I2S audio init failed");
  gAudio.setVolume(gScene.volume);
  gAudio.play(SFX_BOOT);

  gRadar.begin(Serial1, PIN_RADAR_RX, PIN_RADAR_TX, RADAR_BAUD);
  gScene.begin(millis());
  Serial.printf("[hbs] ready, free heap %u bytes\n", (unsigned)ESP.getFreeHeap());
}

void loop() {
  const uint32_t now = millis();

  if (gRadar.poll()) {
    gScene.onRadarFrame(gRadar.targets(), now);
#if RADAR_LOG_RAW
    // One line per radar frame: time, then x,y (mm), speed (cm/s), resolution per slot.
    const RadarTarget* r = gRadar.targets();
    Serial.printf("RAW %lu", (unsigned long)now);
    for (int i = 0; i < 3; i++) {
      if (r[i].valid) Serial.printf(" | %d,%d,%d,%u", r[i].x, r[i].y, r[i].speed, (unsigned)r[i].res);
      else Serial.print(" | -");
    }
    Serial.println();
#endif
  }

  switch (pollButton(now)) {
    case BTN_SHORT:
      gScene.sensIdx = (gScene.sensIdx + 1) % Scene::SENS_MODES;
      gAudio.play(SFX_CLICK);
      gScene.toast(SENS_TOAST[gScene.sensIdx], now);
      saveSettings();
      break;
    case BTN_DOUBLE:
      gBright = (gBright + 1) % 3;
      gDisplay.setBacklight(BRIGHT_LEVELS[gBright]);
      gAudio.play(SFX_CLICK);
      gScene.toast(BRIGHT_TOAST[gBright], now);
      saveSettings();
      break;
    case BTN_LONG:
      gScene.rangeIdx = (gScene.rangeIdx + 1) % 3;
      gAudio.play(SFX_CLICK);
      gScene.toast(RANGE_TOAST[gScene.rangeIdx], now);
      saveSettings();
      break;
    default:
      break;
  }

  const uint8_t ev = gScene.update(now);
  if (ev & SND_PING) gAudio.play(SFX_PING);
  if (ev & SND_CONTACT) gAudio.play(SFX_CONTACT, gScene.contactDistMm());

  UiState ui;
  gScene.fillUi(ui, now);
  gDisplay.drawFrame(gRenderer, ui);

  // Debug output once every 2 s (open the serial monitor at 115200).
  static uint32_t lastLog = 0, frames = 0;
  frames++;
  if (now - lastLog >= 2000) {
    const RadarTarget* t = gRadar.targets();
    Serial.printf("[hbs] %.1f fps | radar frames %u | T1 %d,%d T2 %d,%d T3 %d,%d mm\n",
                  frames * 1000.0f / (now - lastLog), (unsigned)gRadar.frameCount(),
                  t[0].valid ? t[0].x : 0, t[0].valid ? t[0].y : 0,
                  t[1].valid ? t[1].x : 0, t[1].valid ? t[1].y : 0,
                  t[2].valid ? t[2].x : 0, t[2].valid ? t[2].y : 0);
    lastLog = now;
    frames = 0;
  }
}
