#pragma once
// AP と通信している端末の表（docs/spec.md「計測ロジック 8」）。
// 端末の MAC は RAM 上で重複を除くためだけに使い、ログや SD には出さない。ハード非依存。

#include <cstddef>
#include <cstdint>

#include "params.h"

namespace airscope {

struct StationEntry {
  uint8_t mac[6];
  uint8_t bssid[6];
  uint32_t lastSeenRound;
};

struct StationTable {
  StationEntry entries[params::kMaxStations];
  uint16_t count = 0;
};

// グループ（マルチキャスト・ブロードキャスト）アドレスか
inline bool isGroupAddress(const uint8_t* mac) { return (mac[0] & 0x01) != 0; }

// 端末が見えたことを記録する。同じ端末なら BSSID と周回を更新する。
// グループアドレスや、端末と BSSID が同じもの（AP 自身）、nullptr は数えない。
// 表が満杯なら、最も長く見えていない端末と入れ替える。
void noteStation(StationTable& table, const uint8_t* sta, const uint8_t* bssid, uint32_t round);

// params::kStationExpireRounds 周続けて見えなかった端末を消す
void expireStations(StationTable& table, uint32_t round);

// その AP（BSSID）と通信している端末の数
uint16_t countStations(const StationTable& table, const uint8_t* bssid);

}  // namespace airscope
