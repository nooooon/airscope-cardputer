#include "history.h"

#include <cmath>

namespace airscope {

namespace {
uint8_t pct(float v) {
  if (v <= 0.0f) return 0;
  if (v >= 100.0f) return 100;
  return static_cast<uint8_t>(std::lround(v));
}
}  // namespace

void WaterfallHistory::push(const Report& report) {
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    const ChannelJudgement& j = report.channels[i];
    util[next][i] = j.hasUtil ? pct(j.utilPct) : 0;
    score[next][i] = j.score;
  }
  next = static_cast<uint16_t>((next + 1) % params::kWaterfallRows);
  if (count < params::kWaterfallRows) ++count;
}

const uint8_t* WaterfallHistory::utilAt(size_t age) const {
  if (age >= count) return nullptr;
  return util[(next + params::kWaterfallRows - 1 - age) % params::kWaterfallRows];
}

const uint8_t* WaterfallHistory::scoreAt(size_t age) const {
  if (age >= count) return nullptr;
  return score[(next + params::kWaterfallRows - 1 - age) % params::kWaterfallRows];
}

}  // namespace airscope
