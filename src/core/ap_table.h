#pragma once
// スキャン結果を AP テーブルに統合する処理と、表示用の並べ替え。

#include <cstddef>
#include <cstdint>

#include "ap_info.h"

namespace airscope {

// 1 回分のスキャン結果を表に統合する。
// - BSSID が同じ AP は更新、新しい AP は追加する
// - 表が満杯のときは、新しい AP の方が強ければ最も弱い AP と入れ替える
// - params::kApExpireScans 回続けて見えなかった AP は消す
// scanIndex は 1 から始まるスキャンの番号。
void mergeScan(ApTable& table, const ApInfo* scan, size_t scanCount, uint32_t scanIndex);

enum class SortMode : uint8_t { Rssi, Channel };

// 表のインデックスを並べ替えて out に書く（out は params::kMaxAps 個以上）。
// Rssi：強い順（同じなら ch の小さい順）、Channel：ch の小さい順（同じなら強い順）。
// 戻り値は書いた個数。
size_t sortIndices(const ApTable& table, SortMode mode, uint8_t* out);

}  // namespace airscope
