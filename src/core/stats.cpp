#include "stats.h"

#include <cmath>

namespace airscope {

namespace {
constexpr float kPercent = 100.0f;
constexpr float kBssLoadFull = 255.0f;

float capPercent(float v) { return v > kPercent ? kPercent : v; }
}  // namespace

void addFrame(DwellAccum& acc, const FrameHeader& header, uint32_t lengthBytes, uint32_t airtimeUs,
              int8_t noiseFloor) {
  ++acc.frames;
  acc.bytes += lengthBytes;
  acc.airtimeUs += airtimeUs;
  if (noiseFloor != 0) {  // 0 は値が入っていないものとして扱う
    acc.noiseSum += noiseFloor;
    ++acc.noiseCount;
  }
  if (!header.valid) return;
  if (header.type == FrameType::Data) {
    ++acc.dataFrames;
    if (header.retry) ++acc.dataRetries;
  }
  if (isReservationFrame(header)) {
    acc.reservedUs += header.durationUs;
  }
}

void ChannelHistory::push(const DwellAccum& acc) {
  rounds[next] = acc;
  next = static_cast<uint8_t>((next + 1) % params::kAverageRounds);
  if (count < params::kAverageRounds) ++count;
}

ChannelMetrics computeMetrics(const ChannelHistory& history) {
  ChannelMetrics m;
  if (history.count == 0) return m;

  DwellAccum sum;
  for (uint8_t i = 0; i < history.count; ++i) {
    const DwellAccum& r = history.rounds[i];
    sum.frames += r.frames;
    sum.bytes += r.bytes;
    sum.airtimeUs += r.airtimeUs;
    sum.reservedUs += r.reservedUs;
    sum.dataFrames += r.dataFrames;
    sum.dataRetries += r.dataRetries;
    sum.noiseSum += r.noiseSum;
    sum.noiseCount += r.noiseCount;
    sum.dwellUs += r.dwellUs;
  }
  m.rounds = history.count;
  if (sum.dwellUs > 0) {
    const float dwell = static_cast<float>(sum.dwellUs);
    m.packetsPerSec = static_cast<float>(sum.frames) * 1e6f / dwell;
    m.utilizationPct = capPercent(static_cast<float>(sum.airtimeUs) * kPercent / dwell);
    m.reservedPct = capPercent(static_cast<float>(sum.reservedUs) * kPercent / dwell);
  }
  if (sum.dataFrames >= params::kMinRetrySamples) {
    m.hasRetry = true;
    m.retryPct = static_cast<float>(sum.dataRetries) * kPercent / static_cast<float>(sum.dataFrames);
  }
  if (sum.noiseCount > 0) {
    m.hasNoise = true;
    m.noiseDbm = static_cast<float>(sum.noiseSum) / static_cast<float>(sum.noiseCount);
  }
  return m;
}

int16_t channelBssLoadPct(const ApTable& table, uint8_t channel) {
  int16_t best = -1;
  for (uint8_t i = 0; i < table.count; ++i) {
    const ApInfo& ap = table.aps[i];
    if (ap.channel != channel || !ap.hasBssLoad) continue;
    const int16_t pct = static_cast<int16_t>(std::lround(ap.bssLoadUtil * kPercent / kBssLoadFull));
    if (pct > best) best = pct;
  }
  return best;
}

bool meanNoiseDbm(const ChannelMetrics* metrics, size_t count, float& out) {
  float sum = 0.0f;
  size_t n = 0;
  for (size_t i = 0; i < count; ++i) {
    if (metrics[i].rounds > 0 && metrics[i].hasNoise) {
      sum += metrics[i].noiseDbm;
      ++n;
    }
  }
  if (n == 0) return false;
  out = sum / static_cast<float>(n);
  return true;
}

}  // namespace airscope
