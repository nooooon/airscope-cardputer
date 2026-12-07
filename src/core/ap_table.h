#pragma once
// スキャン結果を AP テーブルに統合する処理と、表示用の並べ替え。

#include <cstddef>
#include <cstdint>

#include "ap_info.h"

namespace airscope {

// BSSID が同じ AP の位置。無ければ -1
int findAp(const ApTable& table, const uint8_t* bssid);

// 並べ替えの結果を uint8_t のインデックスで返すため
static_assert(params::kMaxAps <= 255, "kMaxAps は 255 以下にする");

// 1 つの AP を表に入れる（BSSID が同じなら更新、無ければ追加）。round は今の周回（スキャン）の番号。
// 更新するときは、通信の観測値（traffic）を前の値から引き継ぐ。
// updateRssi が false のときは、既にある AP の RSSI を変えない
// （隣の ch から漏れて聞こえたビーコンの弱い値で上書きしないため）。
// 表が満杯のときは、今回見えていない AP のうち最も長く見えていないものと入れ替える。
// 全部が今回見えているなら、新しい AP の方が強いときだけ最も弱い AP と入れ替える。
void upsertAp(ApTable& table, const ApInfo& ap, uint32_t round, bool updateRssi = true);

// params::kApExpireScans 回続けて見えなかった AP を消す（round - lastSeenScan >= kApExpireScans）。
void expireAps(ApTable& table, uint32_t round);

// 1 回分のスキャン結果を表に統合する。
// - BSSID が同じ AP は更新、新しい AP は追加する
// - params::kApExpireScans 回続けて見えなかった AP は、統合の前に消す
// - 表が満杯のときは、今回見えていない AP のうち最も長く見えていないものと入れ替える。
//   全部が今回見えているなら、新しい AP の方が強いときだけ最も弱い AP と入れ替える
// scanIndex は 1 から始まるスキャンの番号。
void mergeScan(ApTable& table, const ApInfo* scan, size_t scanCount, uint32_t scanIndex);

enum class SortMode : uint8_t { Rssi, Channel };

// 表のインデックスを並べ替えて out に書く（out は params::kMaxAps 個以上）。
// Rssi：強い順（同じなら ch の小さい順）、Channel：ch の小さい順（同じなら強い順）。
// 戻り値は書いた個数。
size_t sortIndices(const ApTable& table, SortMode mode, uint8_t* out);

}  // namespace airscope
