#include "scene.h"

#include <math.h>

#include "config.h"

static const float TAN_FOV = 1.7320508f;  // tan(60 deg); recomputed in begin() from RADAR_FOV_DEG
static float gTanFov = TAN_FOV;

// Per-contact filter settings for each sensitivity mode (see config.h).
struct SensParams { int minRangeMm, confirm, nearConfirm, ghostRateCms; };
static const SensParams SENS[Scene::SENS_MODES] = {
    {RADAR_SENS_LOW_MIN_RANGE_MM, RADAR_SENS_LOW_CONFIRM_FRAMES, RADAR_SENS_LOW_NEAR_CONFIRM,
     RADAR_SENS_LOW_GHOST_RATE_CMS},
    {RADAR_MIN_RANGE_MM, RADAR_CONFIRM_FRAMES, RADAR_NEAR_CONFIRM_FRAMES, RADAR_GHOST_RATE_CMS},
    {RADAR_SENS_HIGH_MIN_RANGE_MM, RADAR_SENS_HIGH_CONFIRM_FRAMES, RADAR_SENS_HIGH_NEAR_CONFIRM,
     RADAR_SENS_HIGH_GHOST_RATE_CMS},
    {RADAR_SENS_XHIGH_MIN_RANGE_MM, RADAR_SENS_XHIGH_CONFIRM_FRAMES, RADAR_SENS_XHIGH_NEAR_CONFIRM,
     RADAR_SENS_XHIGH_GHOST_RATE_CMS},
};

void Scene::begin(uint32_t now) {
  gTanFov = tanf(RADAR_FOV_DEG * 3.14159265f / 180.0f);
  pulseStart_ = now;
  revealed_ = 0;
  blipCount_ = 0;
  for (auto& t : tracks_) resetTrack(t);
}

void Scene::resetTrack(Track& t) {
  t.x = t.y = 0;
  t.valid = t.confirmed = t.duplicate = false;
  t.hits = 0;
  t.lastSeen = 0;
  t.histLen = t.histHead = 0;
}

// A real body that moves towards or away from the radar also shows up in the
// radar's Doppler speed. Ghosts (reflections, the holder seen through the back
// of the module) often slide in range while the Doppler speed stays near 0.
// Returns false if the last ~1 s of range change is not backed by Doppler speed.
bool Scene::kinematicsOk(Track& t, uint32_t now, int ghostRateCms) {
  if (t.histLen < 2) return true;
  const int newest = (t.histHead + HIST - 1) % HIST;
  int oldest = -1;
  int maxV = 0;
  for (int k = 0; k < t.histLen; k++) {  // walk back from newest
    const int idx = (newest - k + HIST) % HIST;
    if (now - t.histT[idx] > (uint32_t)RADAR_KIN_WINDOW_MS) break;
    oldest = idx;
    const int v = t.histV[idx] < 0 ? -t.histV[idx] : t.histV[idx];
    if (v > maxV) maxV = v;
  }
  if (oldest < 0 || oldest == newest) return true;
  const float dt = (float)(t.histT[newest] - t.histT[oldest]) / 1000.0f;
  if (dt < RADAR_KIN_WINDOW_MS * 0.0006f) return true;  // window not filled yet
  const float rangeRate = fabsf(t.histR[newest] - t.histR[oldest]) / dt / 10.0f;  // cm/s
  // Only a clear mismatch counts: sliding fast while the Doppler speed never
  // rises above the radar's smallest step. Anyone actually walking shows more.
  return !(rangeRate > ghostRateCms && maxV <= RADAR_GHOST_DOPPLER_MAX_CMS);
}

// Feeds one radar measurement into a track: smoothing, history, ghost check, confirmation.
void Scene::updateTrack(Track& tr, float x, float y, int16_t speed, uint32_t now, int confirm,
                        int nearConfirm, int ghostRateCms) {
  const float range = sqrtf(x * x + y * y);
  if (!tr.valid) {
    resetTrack(tr);
    tr.x = x; tr.y = y;
  } else {
    tr.x += (x - tr.x) * 0.5f;
    tr.y += (y - tr.y) * 0.5f;
  }
  tr.valid = true;
  tr.lastSeen = now;
  tr.histT[tr.histHead] = now;
  tr.histR[tr.histHead] = range;
  tr.histV[tr.histHead] = speed;
  tr.histHead = (tr.histHead + 1) % HIST;
  if (tr.histLen < HIST) tr.histLen++;

  if (!kinematicsOk(tr, now, ghostRateCms)) {
    tr.hits = 0;            // implausible: hide it and make it earn its way back
    tr.confirmed = false;
  } else {
    if (tr.hits < 255) tr.hits++;
    const int need = range < RADAR_NEAR_MM ? nearConfirm : confirm;
    if (tr.hits >= need) tr.confirmed = true;
  }
}

void Scene::onRadarFrame(const RadarTarget t[3], uint32_t now) {
  lastFrame_ = now;
  everFrame_ = true;
  const SensParams& sp = SENS[sensIdx < SENS_MODES ? sensIdx : 1];

  // Measurements worth tracking. Too close = the holder's own hands/body, not a contact.
  float mx[3], my[3];
  int16_t mv[3];
  bool mUsed[3] = {false, false, false};
  int nm = 0;
  for (int i = 0; i < 3; i++) {
    if (!t[i].valid) continue;
    const float x = RADAR_FLIP_X ? -t[i].x : t[i].x;
    const float y = t[i].y;
    if (sqrtf(x * x + y * y) < sp.minRangeMm) continue;
    mx[nm] = x; my[nm] = y; mv[nm] = t[i].speed; nm++;
  }

  // Match measurements to existing tracks by position, nearest pair first. The
  // radar reshuffles its 3 slots when people come and go; matching by slot
  // number would restart a person's confirmation every time that happens.
  bool tUsed[3] = {false, false, false};
  const float gate2 = (float)RADAR_TRACK_GATE_MM * RADAR_TRACK_GATE_MM;
  for (;;) {
    float best = gate2;
    int bi = -1, bj = -1;
    for (int i = 0; i < 3; i++) {
      if (tUsed[i] || !tracks_[i].valid) continue;
      for (int j = 0; j < nm; j++) {
        if (mUsed[j]) continue;
        const float dx = mx[j] - tracks_[i].x, dy = my[j] - tracks_[i].y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < best) { best = d2; bi = i; bj = j; }
      }
    }
    if (bi < 0) break;
    tUsed[bi] = mUsed[bj] = true;
    updateTrack(tracks_[bi], mx[bj], my[bj], mv[bj], now, sp.confirm, sp.nearConfirm, sp.ghostRateCms);
  }

  // Tracks that got nothing this frame: drop them once they've been gone a while.
  // Their slot is then free for a new measurement.
  for (int i = 0; i < 3; i++)
    if (!tUsed[i] && tracks_[i].valid && now - tracks_[i].lastSeen > 400) resetTrack(tracks_[i]);

  // Leftover measurements start new tracks in free slots. If all slots are busy,
  // replace the stalest track that wasn't updated this frame.
  for (int j = 0; j < nm; j++) {
    if (mUsed[j]) continue;
    int slot = -1;
    for (int i = 0; i < 3; i++) {
      if (tUsed[i]) continue;
      if (!tracks_[i].valid) { slot = i; break; }  // a free slot always wins
      if (slot < 0 || tracks_[i].lastSeen < tracks_[slot].lastSeen) slot = i;
    }
    if (slot < 0) break;
    resetTrack(tracks_[slot]);
    tUsed[slot] = mUsed[j] = true;
    updateTrack(tracks_[slot], mx[j], my[j], mv[j], now, sp.confirm, sp.nearConfirm, sp.ghostRateCms);
  }
  markDuplicates();
}

// At longer range the LD2450 often reports one person in two slots: side by
// side (rough angle estimate) or one behind the other on the same bearing
// (a reflection). Keep the strongest (longest-tracked, then nearest) and hide the rest.
void Scene::markDuplicates() {
  float r[3], a[3];
  for (int i = 0; i < 3; i++) {
    tracks_[i].duplicate = false;
    r[i] = sqrtf(tracks_[i].x * tracks_[i].x + tracks_[i].y * tracks_[i].y);
    a[i] = atan2f(tracks_[i].x, tracks_[i].y);
  }
  for (int i = 0; i < 3; i++) {
    const Track& ti = tracks_[i];
    if (!ti.valid || !ti.confirmed) continue;
    for (int j = 0; j < 3; j++) {
      const Track& tj = tracks_[j];
      if (j == i || !tj.valid || !tj.confirmed || tj.duplicate) continue;
      // Something this close is the holder (seen through the back of the radar)
      // or their hands. It must never hide a real person further out.
      if (r[j] < RADAR_HOLDER_MM) continue;
      // Is j the better copy of the same person as i?
      const bool jBetter = tj.hits > ti.hits || (tj.hits == ti.hits && (r[j] < r[i] || (r[j] == r[i] && j < i)));
      if (!jBetter) continue;
      const float dx = ti.x - tj.x, dy = ti.y - tj.y;
      const float nearR = r[i] < r[j] ? r[i] : r[j];
      float mergeR = nearR * RADAR_MERGE_FRAC;
      if (mergeR < RADAR_MERGE_MIN_MM) mergeR = RADAR_MERGE_MIN_MM;
      if (mergeR > RADAR_MERGE_MAX_MM) mergeR = RADAR_MERGE_MAX_MM;
      const bool close = dx * dx + dy * dy < mergeR * mergeR;
      const bool shadow = fabsf(a[i] - a[j]) < RADAR_SHADOW_DEG * 3.14159265f / 180.0f &&
                          fabsf(r[i] - r[j]) < RADAR_SHADOW_RANGE_MM;
      if (close || shadow) { tracks_[i].duplicate = true; break; }
    }
  }
}

bool Scene::project(const Track& t, int16_t& sx, int16_t& sy, int& rpx, uint32_t& distMm) const {
  if (!t.valid || !t.confirmed || t.duplicate || t.y <= 0) return false;
  const float range = RANGE_MM[rangeIdx < 3 ? rangeIdx : 0];
  float d = sqrtf(t.x * t.x + t.y * t.y);
  if (d > range) return false;
  if (fabsf(t.x) > t.y * gTanFov) return false;
  sx = (int16_t)(APEX_X + t.x * FAN_R / range + 0.5f);
  sy = (int16_t)(APEX_Y - t.y * FAN_R / range + 0.5f);
  rpx = (int)(d * FAN_R / range + 0.5f);
  distMm = (uint32_t)d;
  return true;
}

void Scene::addBlip(int16_t x, int16_t y, uint32_t now) {
  if (blipCount_ == MAX_BLIPS) {  // drop the oldest
    for (int i = 1; i < MAX_BLIPS; i++) blips_[i - 1] = blips_[i];
    blipCount_--;
  }
  blips_[blipCount_++] = BlipT{x, y, now};
}

uint8_t Scene::update(uint32_t now) {
  uint8_t ev = SND_NONE;
  const bool radarOk = everFrame_ && (now - lastFrame_) < RADAR_TIMEOUT_MS;

  // New pulse?
  if (now - pulseStart_ >= PULSE_PERIOD_MS) {
    uint32_t n = (now - pulseStart_) / PULSE_PERIOD_MS;
    pulseStart_ += n * PULSE_PERIOD_MS;
    revealed_ = 0;
    if (radarOk) ev |= SND_PING;
  }

  // Wave front position.
  const uint32_t t = now - pulseStart_;
  const int waveR = (int)((uint64_t)t * FAN_R / WAVE_TRAVEL_MS);

  // Reveal contacts as the wave passes them.
  if (radarOk) {
    for (int i = 0; i < 3; i++) {
      if (revealed_ & (1 << i)) continue;
      int16_t sx, sy; int rpx; uint32_t dist;
      if (!project(tracks_[i], sx, sy, rpx, dist)) continue;
      if (waveR >= rpx) {
        revealed_ |= (1 << i);
        addBlip(sx, sy, now);
        if (!(ev & SND_CONTACT)) { ev |= SND_CONTACT; lastContactMm_ = (uint16_t)dist; }
      }
    }
  }

  // Retire faded blips.
  uint8_t w = 0;
  for (uint8_t i = 0; i < blipCount_; i++)
    if (now - blips_[i].born < BLIP_FADE_MS) blips_[w++] = blips_[i];
  blipCount_ = w;
  return ev;
}

void Scene::fillUi(UiState& s, uint32_t now) const {
  s.mode = UI_RUN;
  s.now = now;
  s.radarOk = everFrame_ && (now - lastFrame_) < RADAR_TIMEOUT_MS;

  const uint32_t t = now - pulseStart_;
  const int waveR = (int)((uint64_t)t * FAN_R / WAVE_TRAVEL_MS);
  s.waveR = (waveR <= FAN_R + WAVE_TAIL) ? (int16_t)waveR : -1;

  s.blipCount = 0;
  for (uint8_t i = 0; i < blipCount_; i++) {
    uint32_t age = now - blips_[i].born;
    if (age >= BLIP_FADE_MS) continue;
    // Hold full brightness briefly, then ease out.
    float k = age < 120 ? 1.0f : 1.0f - (float)(age - 120) / (float)(BLIP_FADE_MS - 120);
    k = k * k;
    s.blips[s.blipCount++] = Blip{blips_[i].x, blips_[i].y, (uint8_t)(255.0f * k)};
  }

  int n = 0;
  for (const auto& tr : tracks_) {
    int16_t sx, sy; int rpx; uint32_t d;
    if (project(tr, sx, sy, rpx, d)) n++;
  }
  s.contacts = s.radarOk ? n : -1;
  s.rangeIdx = rangeIdx;
  s.volume = volume;

  s.toast = nullptr; s.toastA = 0;
  if (toast_) {
    uint32_t age = now - toastAt_;
    if (age < 1500) {
      s.toast = toast_;
      s.toastA = age < 1200 ? 255 : (uint8_t)(255 - (age - 1200) * 255 / 300);
    }
  }
}

void Scene::toast(const char* msg, uint32_t now) {
  toast_ = msg;
  toastAt_ = now;
}
