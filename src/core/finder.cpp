#include "finder.h"

#include <cmath>

#include "params.h"

namespace airscope {

namespace {
// -90dBm で 0、-30dBm で 1
float closeness(float rssi) {
  const float t = (rssi - params::kFinderWeakDbm) / (params::kFinderStrongDbm - params::kFinderWeakDbm);
  if (!(t > 0.0f)) return 0.0f;  // NaN も 0 に
  if (t >= 1.0f) return 1.0f;
  return t;
}

uint32_t lerp(uint32_t a, uint32_t b, float t) {
  return static_cast<uint32_t>(std::lround(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t));
}
}  // namespace

void FinderState::reset(bool nowActive) {
  *this = FinderState{};
  active = nowActive;
}

void FinderState::addSample(int8_t rssi, uint32_t nowMs) {
  if (!hasSample) {
    smoothed = rssi;
    peak = rssi;
    hasSample = true;
  } else {
    smoothed += params::kFinderRssiAlpha * (static_cast<float>(rssi) - smoothed);
    if (rssi > peak) peak = rssi;
  }
  last = rssi;
  lastMs = nowMs;
  ++count;
}

bool FinderState::isLost(uint32_t nowMs) const {
  if (!hasSample) return true;
  return static_cast<uint32_t>(nowMs - lastMs) >= params::kFinderLostMs;
}

uint32_t toneFrequencyHz(float rssi) {
  return lerp(params::kFinderToneLowHz, params::kFinderToneHighHz, closeness(rssi));
}

uint32_t toneIntervalMs(float rssi) {
  return lerp(params::kFinderIntervalSlowMs, params::kFinderIntervalFastMs, closeness(rssi));
}

}  // namespace airscope
