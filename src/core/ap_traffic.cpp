#include "ap_traffic.h"

#include "ap_table.h"

namespace airscope {

namespace {
float blend(float average, float sample, bool first) {
  if (first) return sample;
  return average + params::kApTrafficAlpha * (sample - average);
}
}  // namespace

void accountDataFrame(ApTable& table, StationTable& stations, const FrameHeader& header,
                      uint32_t lengthBytes, uint8_t currentChannel, uint32_t round) {
  if (!header.valid || header.type != FrameType::Data || header.addr1 == nullptr ||
      header.addr2 == nullptr) {
    return;
  }
  const uint8_t* bssid = nullptr;
  const uint8_t* sta = nullptr;
  if (header.toDs && !header.fromDs) {  // 端末 → AP
    bssid = header.addr1;
    sta = header.addr2;
  } else if (header.fromDs && !header.toDs) {  // AP → 端末
    bssid = header.addr2;
    sta = header.addr1;
  } else {
    return;
  }
  const int index = findAp(table, bssid);
  if (index < 0) return;
  noteStation(stations, sta, bssid, round);

  ApInfo& ap = table.aps[index];
  if (ap.channel != currentChannel) return;
  ap.traffic.dwellBytes += lengthBytes;
  ++ap.traffic.dwellFrames;
  if (header.retry) ++ap.traffic.dwellRetries;
}

void finishApDwell(ApTable& table, uint8_t channel, uint32_t dwellUs) {
  if (dwellUs == 0) return;
  const float seconds = static_cast<float>(dwellUs) / 1e6f;
  for (uint8_t i = 0; i < table.count; ++i) {
    ApTraffic& t = table.aps[i].traffic;
    if (table.aps[i].channel != channel) continue;
    const bool first = !t.measured;
    t.bytesPerSec = blend(t.bytesPerSec, static_cast<float>(t.dwellBytes) / seconds, first);
    t.framesPerSec = blend(t.framesPerSec, static_cast<float>(t.dwellFrames) / seconds, first);
    t.framesPerDwell = blend(t.framesPerDwell, static_cast<float>(t.dwellFrames), first);
    t.retriesPerDwell = blend(t.retriesPerDwell, static_cast<float>(t.dwellRetries), first);
    t.measured = true;
    t.dwellBytes = 0;
    t.dwellFrames = 0;
    t.dwellRetries = 0;
  }
}

void discardApDwell(ApTable& table) {
  for (uint8_t i = 0; i < table.count; ++i) {
    ApTraffic& t = table.aps[i].traffic;
    t.dwellBytes = 0;
    t.dwellFrames = 0;
    t.dwellRetries = 0;
  }
}

void updateStationCounts(ApTable& table, const StationTable& stations) {
  for (uint8_t i = 0; i < table.count; ++i) {
    const uint16_t n = countStations(stations, table.aps[i].bssid);
    table.aps[i].traffic.stations = n > 255 ? 255 : static_cast<uint8_t>(n);
  }
}

bool apRetryPct(const ApTraffic& traffic, float& out) {
  // 平均はおよそ kAverageRounds 回分の滞在を表すので、その合計でサンプル数を見る
  const float samples = traffic.framesPerDwell * static_cast<float>(params::kAverageRounds);
  if (!traffic.measured || samples < static_cast<float>(params::kMinRetrySamples)) return false;
  out = traffic.retriesPerDwell * 100.0f / traffic.framesPerDwell;
  return true;
}

}  // namespace airscope
