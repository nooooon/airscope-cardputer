#include "stations.h"

#include <cstring>

namespace airscope {

namespace {
bool sameMac(const uint8_t* a, const uint8_t* b) { return std::memcmp(a, b, 6) == 0; }
}  // namespace

void noteStation(StationTable& table, const uint8_t* sta, const uint8_t* bssid, uint32_t round) {
  if (sta == nullptr || bssid == nullptr || isGroupAddress(sta) || sameMac(sta, bssid)) return;
  int oldest = -1;
  for (uint16_t i = 0; i < table.count; ++i) {
    StationEntry& e = table.entries[i];
    if (sameMac(e.mac, sta)) {
      std::memcpy(e.bssid, bssid, 6);  // 別の AP に移った端末もある
      e.lastSeenRound = round;
      return;
    }
    // 周回の番号が一周しても比べられるよう、見えなかった周回数（差）で比べる
    if (oldest < 0 || round - e.lastSeenRound > round - table.entries[oldest].lastSeenRound) {
      oldest = i;
    }
  }
  StationEntry* slot = nullptr;
  if (table.count < params::kMaxStations) {
    slot = &table.entries[table.count++];
  } else {
    slot = &table.entries[oldest];
  }
  std::memcpy(slot->mac, sta, 6);
  std::memcpy(slot->bssid, bssid, 6);
  slot->lastSeenRound = round;
}

void expireStations(StationTable& table, uint32_t round) {
  uint16_t kept = 0;
  for (uint16_t i = 0; i < table.count; ++i) {
    if (round - table.entries[i].lastSeenRound >= params::kStationExpireRounds) continue;
    if (kept != i) table.entries[kept] = table.entries[i];
    ++kept;
  }
  table.count = kept;
}

uint16_t countStations(const StationTable& table, const uint8_t* bssid) {
  uint16_t n = 0;
  for (uint16_t i = 0; i < table.count; ++i) {
    if (sameMac(table.entries[i].bssid, bssid)) ++n;
  }
  return n;
}

}  // namespace airscope
