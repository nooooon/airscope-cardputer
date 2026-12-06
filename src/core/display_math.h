#pragma once
// 画面表示のための数値の計算（滞在時間の切り替え、目盛りの上限、短い数値表記）。
// ハード非依存（Arduino のヘッダーを include しない）。

#include <cstddef>
#include <cstdint>

namespace airscope {

// 滞在時間の選択肢（params::kDwellOptionsMs）の中で step 段だけ動かした値。端では止まる。
// current が選択肢に無いときは、それ以上で最も近い選択肢を起点にする。
uint32_t stepDwellMs(uint32_t current, int step);

// 棒グラフの目盛りの上限：value 以上で 1・2・5 × 10^n の最小値（minimum 未満にはしない）
uint32_t niceScaleMax(float value, uint32_t minimum);

// 4 文字以内の数値表記：999 まではそのまま、9999 までは "1.2k"、それ以上は "12k"。負の値は 0 とする。
void formatCompact(float value, char* out, size_t size);

}  // namespace airscope
