#pragma once
// 混雑スコアと、スコアだけで見た推奨 ch（docs/spec.md「計測ロジック 1」）。

#include <cstdint>

#include "ap_info.h"
#include "params.h"

namespace airscope {

struct ChannelScores {
  float raw[params::kChannelCount] = {};      // S(c)：重みを掛けた AP の強さの合計。index 0 が ch1
  uint8_t score[params::kChannelCount] = {};    // 0〜100：S(c) を kScoreFullAps 台分で 100 とした絶対値
  uint8_t apCount[params::kChannelCount] = {};  // primary ch ごとの AP 数
  uint8_t overlapCount[params::kChannelCount] = {};  // その ch に重なる AP の数（S(c) に 0 より大きく効く AP）
  uint8_t recommended = 0;                      // S(c) が最小の ch。AP が無ければ 0（総合判定は report.h）
};

// ch の差 d に応じた重なりの重み w(d)
float overlapWeight(int distance);

// AP 1 台の強さ（0〜1）：-90dBm で 0、-50dBm 以上で 1、その間は dB の直線
float apStrength(int8_t rssi);

// 40MHz 幅の AP のセカンダリ ch（20MHz なら 0）。範囲外の ch もそのまま返す。
int secondaryChannel(uint8_t primary, SecondChannel second);

void computeChannelScores(const ApTable& table, ChannelScores& out);

}  // namespace airscope
