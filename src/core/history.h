#pragma once
// ウォーターフォール用の履歴（docs/spec.md「計測ロジック 9」）。1 行 = 1 周。ハード非依存。

#include <cstddef>
#include <cstdint>

#include "params.h"
#include "report.h"

namespace airscope {

struct WaterfallHistory {
  uint8_t util[params::kWaterfallRows][params::kChannelCount] = {};   // 判定に使った利用率（%）
  uint8_t score[params::kWaterfallRows][params::kChannelCount] = {};  // 判定スコア
  uint16_t count = 0;  // 入っている行数
  uint16_t next = 0;   // 次に書く位置

  // レポートから 1 行足す（いっぱいなら最も古い行を上書きする）
  void push(const Report& report);
  // age 行前（0 が最新）の行。無ければ nullptr
  const uint8_t* utilAt(size_t age) const;
  const uint8_t* scoreAt(size_t age) const;
};

}  // namespace airscope
