#pragma once
// 画面の並び（ScreenManager の画面の表と、ヘルプの文言の表で共通に使う）。

#include <cstdint>

#include "core/key_map.h"

namespace airscope {

// 0〜6 が数字キー 1〜7 の画面、その後ろが文字キーの画面
constexpr uint8_t kApListIndex = 2;
constexpr uint8_t kFinderIndex = kNumberKeyScreenCount;
constexpr uint8_t kBleIndex = kFinderIndex + 1;
constexpr uint8_t kScreenCount = kBleIndex + 1;

// ステータスバーの左に出す、画面を開くキー
constexpr char kScreenKeys[kScreenCount] = {'1', '2', '3', '4', '5', '6', '7', 'f', 'b'};

}  // namespace airscope
