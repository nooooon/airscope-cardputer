#pragma once
// フレームの送信時間（エアタイム）の推定。docs/spec.md「計測ロジック 2」。
// t = プリアンブル + 8 × 長さ / 通信速度

#include <cstdint>

namespace airscope {

// 受信情報（rx_ctrl）のうち、通信速度に関わる値
struct RxRate {
  uint8_t sigMode = 0;  // 0: 11b/g、1: 11n（HT）、3: 11ac（2.4GHz では来ない）
  uint8_t rate = 0;     // sigMode 0 のときのレート番号（ESP-IDF の WIFI_PHY_RATE_*）
  uint8_t mcs = 0;      // sigMode 1 のときの MCS
  bool cwb40 = false;   // 40MHz 幅
  bool sgi = false;     // Short GI
};

// 通信速度（kbps）。表に無いものは 0。
uint32_t phyRateKbps(const RxRate& r);

// プリアンブルの時間（µs）。表に無いものは 0。
uint32_t preambleUs(const RxRate& r);

// 11b のレート（1/2/5.5/11Mbps）か
bool is11bRate(const RxRate& r);

// 送信時間（µs）。表に無いレートは 0（利用率に数えない）。lengthBytes は FCS 込み。
uint32_t airtimeUs(const RxRate& r, uint32_t lengthBytes);

}  // namespace airscope
