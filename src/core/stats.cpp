#include "stats.h"

#include <cmath>

namespace airscope {

namespace {
constexpr float kPercent = 100.0f;
constexpr float kBssLoadFull = 255.0f;

float capPercent(float v) { return v > kPercent ? kPercent : v; }
}  // namespace

void addFrame(DwellAccum& acc, const FrameHeader& header, const RxFrameInfo& info) {
  const uint32_t airtimeUs = info.airtimeUs;
  const uint32_t rxTimeUs = info.rxTimeUs;
  ++acc.frames;
  acc.bytes += info.lengthBytes;
  acc.airtimeUs += airtimeUs;
  if (info.noiseFloor != 0) {  // 0 は値が入っていないものとして扱う
    acc.noiseSum += info.noiseFloor;
    ++acc.noiseCount;
  }
  if (!header.valid) return;
  if (header.type == FrameType::Data) {
    ++acc.dataFrames;
    if (header.retry) ++acc.dataRetries;
    // 端末 → AP（ToDS）のデータが 11b のレートなら、11b の端末がいる。
    // 11n の端末も Null・EAPOL・再送を低いレートで送るので、QoS なしの Data（再送でない）だけ数える
    if (info.is11bRate && header.toDs && !header.fromDs && isPlainData(header) && !header.retry) {
      ++acc.legacy11bFrames;
    }
  }
  if (header.type == FrameType::Management && header.subtype == subtype::kBeacon) {
    acc.beaconAirtimeUs += airtimeUs;
  }
  if (isReservationFrame(header) && header.durationUs > 0) {
    const uint32_t start = rxTimeUs + airtimeUs;  // 予約はフレームの送信が終わってから
    const uint32_t end = start + header.durationUs;
    // 時刻は一周するので、差を符号付きで比べる
    uint32_t from = start;
    if (acc.hasNav && static_cast<int32_t>(acc.navEndUs - start) > 0) from = acc.navEndUs;
    if (static_cast<int32_t>(end - from) > 0) {
      acc.reservedUs += end - from;
    }
    if (!acc.hasNav || static_cast<int32_t>(end - acc.navEndUs) > 0) {
      acc.navEndUs = end;
      acc.hasNav = true;
    }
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
    sum.beaconAirtimeUs += r.beaconAirtimeUs;
    sum.legacy11bFrames += r.legacy11bFrames;
  }
  m.legacy11bFrames = sum.legacy11bFrames;
  m.rounds = history.count;
  if (sum.dwellUs > 0) {
    const float dwell = static_cast<float>(sum.dwellUs);
    m.packetsPerSec = static_cast<float>(sum.frames) * 1e6f / dwell;
    m.utilizationPct = capPercent(static_cast<float>(sum.airtimeUs) * kPercent / dwell);
    m.reservedPct = capPercent(static_cast<float>(sum.reservedUs) * kPercent / dwell);
    m.beaconAirtimePct = capPercent(static_cast<float>(sum.beaconAirtimeUs) * kPercent / dwell);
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
