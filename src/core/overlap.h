#pragma once
// 重なり表示用：AP が占める周波数の範囲を ch 単位で表す。

#include <cstdint>

#include "ap_info.h"

namespace airscope {

struct ChannelSpan {
  float center;     // 山の中心（ch 単位）
  float halfWidth;  // 中心から端までの幅（ch 単位）
};

// 20MHz は ch±2、40MHz はセカンダリ側に 2ch ずらした中心から ±4。
ChannelSpan apSpan(uint8_t channel, SecondChannel second);

}  // namespace airscope
