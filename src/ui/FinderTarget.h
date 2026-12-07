#pragma once
// AP 探索の目標（AP 一覧で選んだ AP）。UI の RAM 上だけで使う。

#include <cstdint>

namespace airscope {

struct FinderTarget {
  uint8_t bssid[6] = {};
  uint8_t channel = 0;
  char ssid[33] = {};
};

}  // namespace airscope
