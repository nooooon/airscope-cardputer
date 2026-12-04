#pragma once
// 色・フォント・画面寸法・描画周期の定数をまとめる。
// 混雑スコアの閾値は P1 で追加する。

#include <M5GFX.h>
#include <cstdint>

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

// 混雑スコア（0〜100）の色分けの閾値：〜33 は空き、〜66 はやや混雑、それ以上は混雑
constexpr uint8_t kScoreFreeMax = 33;
constexpr uint8_t kScoreBusyMax = 66;

inline uint16_t colorForScore(uint8_t score) {
  if (score <= kScoreFreeMax) return kFree;
  if (score <= kScoreBusyMax) return kBusy;
  return kCongested;
}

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

}  // namespace theme
}  // namespace airscope
