#include "scoring.h"

#include <cmath>
#include <cstdlib>

namespace airscope {

namespace {

bool inRange(int ch) { return ch >= params::kMinChannel && ch <= params::kMaxChannel; }

void addContribution(float* raw, int centerCh, float strength) {
  for (int c = params::kMinChannel; c <= params::kMaxChannel; ++c) {
    raw[c - params::kMinChannel] += overlapWeight(std::abs(c - centerCh)) * strength;
  }
}

}  // namespace

float overlapWeight(int distance) {
  if (distance < 0) distance = -distance;
  if (distance >= params::kOverlapWeightCount) return 0.0f;
  return params::kOverlapWeights[distance];
}

float rssiToLinear(int8_t rssi) {
  return std::pow(10.0f, (static_cast<float>(rssi) + params::kRssiOffsetDb) / params::kRssiDivisor);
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

    const float strength = rssiToLinear(ap.rssi);
    addContribution(out.raw, ap.channel, strength);
    if (ap.second != SecondChannel::None) {
      addContribution(out.raw, secondaryChannel(ap.channel, ap.second), strength);
    }
  }
  if (apTotal == 0) return;

  float maxRaw = 0.0f;
  int best = 0;
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    if (out.raw[i] > maxRaw) maxRaw = out.raw[i];
    if (out.raw[i] < out.raw[best]) best = static_cast<int>(i);
  }
  out.recommended = static_cast<uint8_t>(best + params::kMinChannel);
  if (maxRaw <= 0.0f) return;
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    out.normalized[i] =
        static_cast<uint8_t>(std::lround(out.raw[i] / maxRaw * static_cast<float>(params::kScoreMax)));
  }
}

}  // namespace airscope
