#pragma once
// AP の情報（スキャン結果やビーコン解析の結果）。ハード非依存。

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
  Owe,  // Enhanced Open（暗号化あり・認証なし）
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
  bool phyAx = false;  // ビーコンの HE Capabilities から判定（スキャン結果では分からない）
  // ビーコンの BSS Load（AP 自身が測った値）。無い AP もある
  bool hasBssLoad = false;
  uint8_t bssLoadUtil = 0;       // チャンネル利用率 0〜255（255 が 100%）
  uint16_t bssLoadStations = 0;  // 接続台数
  uint32_t lastSeenScan = 0;  // 最後に見えたスキャンの番号（巡回受信では周回の番号）
};

struct ApTable {
  ApInfo aps[params::kMaxAps];
  uint8_t count = 0;
};

// 暗号化方式の短いラベル（例："WPA2"）
const char* securityLabel(Security security);

// 対応する最も新しい規格のラベル（"ax" / "n" / "g" / "b"、不明なら "-"）
const char* standardLabel(const ApInfo& ap);

}  // namespace airscope
