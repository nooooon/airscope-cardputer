#pragma once
// AP の情報（スキャン結果を収集層から受け取る形）。ハード非依存。

#include <cstdint>

#include "params.h"

namespace airscope {

// 40MHz 幅のときのセカンダリ ch の位置
enum class SecondChannel : uint8_t { None, Above, Below };

enum class Security : uint8_t {
  Open,
  Wep,
  Wpa,
  Wpa2,
  WpaWpa2,
  Wpa3,
  Wpa2Wpa3,
  Enterprise,
  Wapi,
  Owe,
  Unknown,
};

struct ApInfo {
  char ssid[33] = {};       // NUL 終端。空文字は非公開 SSID
  uint8_t bssid[6] = {};    // 重複判定と AP 一覧の表示だけに使う（ログには出さない）
  uint8_t channel = 0;      // primary ch
  int8_t rssi = -100;
  SecondChannel second = SecondChannel::None;
  Security security = Security::Unknown;
  bool phyB = false;
  bool phyG = false;
  bool phyN = false;
  uint32_t lastSeenScan = 0;  // 最後に見えたスキャンの番号
};

struct ApTable {
  ApInfo aps[params::kMaxAps];
  uint8_t count = 0;
};

// 暗号化方式の短いラベル（例："WPA2"）
const char* securityLabel(Security security);

// 対応する最も新しい規格のラベル（"n" / "g" / "b"、不明なら "-"）
const char* standardLabel(const ApInfo& ap);

}  // namespace airscope
