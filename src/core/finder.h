#pragma once
// AP 探索（docs/spec.md「計測ロジック 10」）：目標の AP の RSSI を滑らかにし、音の高さと間隔に変える。
// ハード非依存。

#include <cstdint>

namespace airscope {

struct FinderState {
  bool active = false;     // 探索中か
  bool hasSample = false;  // ビーコンを 1 回でも受けたか
  float smoothed = 0.0f;   // RSSI の指数移動平均（dBm）
  int8_t last = 0;         // 最後に受けた RSSI
  int8_t peak = 0;         // 探し始めてからの最大値
  uint32_t lastMs = 0;     // 最後に受けた時刻（millis）
  uint32_t count = 0;      // 受けたビーコンの数

  // 探索を始める（true）／やめる（false）。値は消す
  void reset(bool nowActive);
  void addSample(int8_t rssi, uint32_t nowMs);
  // ビーコンが kFinderLostMs 以上来ていない（まだ 1 回も来ていないときも true）。millis の一周に強い
  bool isLost(uint32_t nowMs) const;
};

// RSSI（dBm）から音の高さ（Hz）と鳴らす間隔（ms）。範囲外は端の値
uint32_t toneFrequencyHz(float rssi);
uint32_t toneIntervalMs(float rssi);

}  // namespace airscope
