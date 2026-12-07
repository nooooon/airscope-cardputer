#pragma once
// 色・フォント・画面寸法・描画周期・表示の閾値の定数をまとめる。

#include <M5GFX.h>
#include <cstdint>

#include "core/params.h"

namespace airscope {
namespace theme {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// 画面寸法
constexpr int kScreenWidth = 240;
constexpr int kScreenHeight = 135;
constexpr int kStatusBarHeight = 12;

// 描画周期（10fps）
constexpr uint32_t kFramePeriodMs = 100;
// キー入力を見る周期。描画と同じ 100ms だと、それより短い押下（連打）を取りこぼすので短くする
constexpr uint32_t kInputPeriodMs = 20;
static_assert(kFramePeriodMs % kInputPeriodMs == 0, "描画周期は入力周期の倍数にする");
// 電池残量の読み取り間隔
constexpr uint32_t kBatteryPollMs = 2000;

// 色
constexpr uint16_t kBackground = rgb565(0, 0, 0);
constexpr uint16_t kText = rgb565(200, 200, 200);       // 明るいグレー
constexpr uint16_t kTextDim = rgb565(110, 110, 110);
constexpr uint16_t kHighlight = rgb565(255, 255, 255);  // 強調は白
constexpr uint16_t kStatusBarBg = rgb565(40, 40, 40);
constexpr uint16_t kFree = rgb565(0, 200, 80);          // 空き
constexpr uint16_t kBusy = rgb565(230, 200, 0);         // やや混雑
constexpr uint16_t kCongested = rgb565(230, 40, 40);    // 混雑

// 色分けの閾値は総合判定の理由と共通なので params.h に置く
constexpr uint8_t kScoreFreeMax = params::kScoreFreeMax;
constexpr uint8_t kScoreBusyMax = params::kScoreBusyMax;

inline uint16_t colorForScore(uint8_t score) {
  if (score <= kScoreFreeMax) return kFree;
  if (score <= kScoreBusyMax) return kBusy;
  return kCongested;
}

constexpr float kUtilFreeMaxPct = params::kUtilFreeMaxPct;
constexpr float kUtilBusyMaxPct = params::kUtilBusyMaxPct;
constexpr float kRetryFreeMaxPct = params::kRetryFreeMaxPct;
constexpr float kRetryBusyMaxPct = params::kRetryBusyMaxPct;
constexpr float kNoiseHighDiffDb = params::kNoiseHighDiffDb;

inline uint16_t colorForLevel(float value, float freeMax, float busyMax) {
  if (value <= freeMax) return kFree;
  if (value <= busyMax) return kBusy;
  return kCongested;
}
inline uint16_t colorForUtil(float pct) { return colorForLevel(pct, kUtilFreeMaxPct, kUtilBusyMaxPct); }
inline uint16_t colorForRetry(float pct) {
  return colorForLevel(pct, kRetryFreeMaxPct, kRetryBusyMaxPct);
}

// ウォーターフォールの色：0→暗い緑、33→緑、66→黄、100→赤（間は直線でつなぐ）
inline uint16_t heatColor(uint8_t value) {
  struct Stop {
    uint8_t at, r, g, b;
  };
  constexpr Stop kStops[] = {
      {0, 0, 40, 0}, {kScoreFreeMax, 0, 200, 80}, {kScoreBusyMax, 230, 200, 0}, {100, 230, 40, 40}};
  if (value >= 100) return rgb565(230, 40, 40);
  for (size_t i = 1; i < sizeof(kStops) / sizeof(kStops[0]); ++i) {
    const Stop& a = kStops[i - 1];
    const Stop& b = kStops[i];
    if (value > b.at) continue;
    const int span = b.at - a.at;
    const int t = value - a.at;
    auto mix = [&](uint8_t x, uint8_t y) {
      return static_cast<uint8_t>(x + (static_cast<int>(y) - static_cast<int>(x)) * t / span);
    };
    return rgb565(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b));
  }
  return rgb565(230, 40, 40);
}

// AP 探索の近さの棒：近さ（0〜1、-90〜-30dBm）がこれ以上なら緑、その下は黄、さらに下は赤
constexpr float kFinderNearMin = 0.66f;
constexpr float kFinderMidMin = 0.33f;
inline uint16_t colorForCloseness(float t) {
  if (t >= kFinderNearMin) return kFree;
  if (t >= kFinderMidMin) return kBusy;
  return kCongested;
}

// BLE の RSSI の分布の棒：強い区分ほど緑（区分 0〜1 は緑、2〜3 は黄、それより弱いと赤）
constexpr size_t kBleStrongBuckets = 2;
constexpr size_t kBleMidBuckets = 4;
inline uint16_t colorForBleRssiBucket(size_t bucket) {
  if (bucket < kBleStrongBuckets) return kFree;
  if (bucket < kBleMidBuckets) return kBusy;
  return kCongested;
}

// 操作ヘルプ（h キー）
constexpr uint32_t kHelpHintMs = 5000;  // 画面を使えるようになってから、ステータスバーに「h:ヘルプ」を出す時間
constexpr int kHelpTitleHeight = 14;    // 見出しの行
constexpr int kHelpRowHeight = 11;      // 操作の行（efontJA_10）
constexpr int kHelpKeyWidth = 36;       // キーの列の幅

// 警告の印（ステータスバーの「!」）
constexpr uint16_t kWarning = kBusy;

// トラフィック画面：パケット数/秒の目盛りの最小値
constexpr uint32_t kPacketScaleMin = 50;

// 重なり表示・AP 一覧の RSSI の範囲（dBm）
constexpr int kRssiPlotTop = -40;
constexpr int kRssiPlotBottom = -90;

// 重なり表示で AP ごとに順番に使う色
constexpr uint16_t kApPalette[] = {
    rgb565(80, 200, 255), rgb565(255, 140, 60), rgb565(170, 120, 255), rgb565(80, 230, 160),
    rgb565(255, 100, 180), rgb565(230, 230, 90), rgb565(120, 160, 255), rgb565(255, 190, 150),
};
constexpr size_t kApPaletteSize = sizeof(kApPalette) / sizeof(kApPalette[0]);

// 非公開 SSID の表示
constexpr const char* kHiddenSsidLabel = "(非公開)";

// フォント
inline const lgfx::IFont* fontJaSmall() { return &fonts::efontJA_10; }
inline const lgfx::IFont* fontJa() { return &fonts::efontJA_12; }
inline const lgfx::IFont* fontMono() { return &fonts::Font0; }  // 6x8 等幅
inline const lgfx::IFont* fontTiny() { return &fonts::TomThumb; }  // 4x6、棒の上の数値用

}  // namespace theme
}  // namespace airscope
