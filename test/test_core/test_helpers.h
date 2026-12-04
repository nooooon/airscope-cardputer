#pragma once
// テスト用の AP を作る補助関数。MAC アドレスはダミー値。

#include <cstdio>
#include <cstring>

#include "core/ap_info.h"

inline airscope::ApInfo makeAp(uint8_t id, uint8_t channel, int8_t rssi,
                               airscope::SecondChannel second = airscope::SecondChannel::None) {
  airscope::ApInfo ap;
  const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, id};  // ローカル管理アドレスのダミー
  std::memcpy(ap.bssid, bssid, sizeof(bssid));
  std::snprintf(ap.ssid, sizeof(ap.ssid), "AP%u", static_cast<unsigned>(id));
  ap.channel = channel;
  ap.rssi = rssi;
  ap.second = second;
  return ap;
}
