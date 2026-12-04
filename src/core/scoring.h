#pragma once
// 混雑スコアと推奨 ch（docs/spec.md「計測ロジック 1」）。

#include <cstdint>

#include "ap_info.h"
#include "params.h"

namespace airscope {

struct ChannelScores {
  float raw[params::kChannelCount] = {};         // S(c)。index 0 が ch1
  uint8_t normalized[params::kChannelCount] = {};  // 0〜100（全 ch の最大値で正規化）
  uint8_t apCount[params::kChannelCount] = {};     // primary ch ごとの AP 数
  uint8_t recommended = 0;                         // 推奨 ch。AP が無ければ 0
};

// ch の差 d に応じた重なりの重み w(d)
float overlapWeight(int distance);

// RSSI（dBm）を線形の強さ 10^((RSSI + 100) / 20) に直す
float rssiToLinear(int8_t rssi);

// 40MHz 幅の AP のセカンダリ ch（20MHz なら 0）。範囲外の ch もそのまま返す。
int secondaryChannel(uint8_t primary, SecondChannel second);

void computeChannelScores(const ApTable& table, ChannelScores& out);

}  // namespace airscope
