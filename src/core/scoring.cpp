#include "scoring.h"

#include <cmath>
#include <cstdlib>

namespace airscope {

namespace {

bool inRange(int ch) { return ch >= params::kMinChannel && ch <= params::kMaxChannel; }

// AP 1 台分を足す。touched には、この AP が効いた ch に印を付ける
void addContribution(float* raw, bool* touched, int centerCh, float strength) {
  for (int c = params::kMinChannel; c <= params::kMaxChannel; ++c) {
    const float v = overlapWeight(std::abs(c - centerCh)) * strength;
    raw[c - params::kMinChannel] += v;
    if (v > 0.0f) touched[c - params::kMinChannel] = true;
  }
}

}  // namespace

float overlapWeight(int distance) {
  if (distance < 0) distance = -distance;
  if (distance >= params::kOverlapWeightCount) return 0.0f;
  return params::kOverlapWeights[distance];
}

float apStrength(int8_t rssi) {
  const float t = (static_cast<float>(rssi) - params::kStrengthZeroDbm) /
                  (params::kStrengthFullDbm - params::kStrengthZeroDbm);
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t;
}

int secondaryChannel(uint8_t primary, SecondChannel second) {
  switch (second) {
    case SecondChannel::Above: return primary + params::kSecondaryChannelOffset;
    case SecondChannel::Below: return primary - params::kSecondaryChannelOffset;
    case SecondChannel::None: break;
  }
  return 0;
}

void computeChannelScores(const ApTable& table, ChannelScores& out) {
  out = ChannelScores{};
  int apTotal = 0;
  for (uint8_t i = 0; i < table.count; ++i) {
    const ApInfo& ap = table.aps[i];
    if (!inRange(ap.channel)) continue;
    ++apTotal;
    ++out.apCount[ap.channel - params::kMinChannel];

    const float strength = apStrength(ap.rssi);
    bool touched[params::kChannelCount] = {};
    addContribution(out.raw, touched, ap.channel, strength);
    if (ap.second != SecondChannel::None) {
      addContribution(out.raw, touched, secondaryChannel(ap.channel, ap.second), strength);
    }
    for (size_t c = 0; c < params::kChannelCount; ++c) {
      if (touched[c] && out.overlapCount[c] < 255) ++out.overlapCount[c];
    }
  }
  if (apTotal == 0) return;

  int best = 0;
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    if (out.raw[i] < out.raw[best]) best = static_cast<int>(i);
    const float scaled = out.raw[i] / params::kScoreFullAps * static_cast<float>(params::kScoreMax);
    out.score[i] = scaled >= params::kScoreMax ? params::kScoreMax
                                                : static_cast<uint8_t>(std::lround(scaled));
  }
  out.recommended = static_cast<uint8_t>(best + params::kMinChannel);
}

}  // namespace airscope
