#pragma once
// ビーコンの解析（SSID、DS、対応レート、HT/HE Capabilities、HT Operation、BSS Load、RSN/WPA）。

#include <cstddef>
#include <cstdint>

#include "ap_info.h"

namespace airscope {

namespace ie {
constexpr uint8_t kSsid = 0;
constexpr uint8_t kSupportedRates = 1;
constexpr uint8_t kDsParameter = 3;
constexpr uint8_t kTim = 5;
constexpr uint8_t kCountry = 7;
constexpr uint8_t kBssLoad = 11;
constexpr uint8_t kErp = 42;
constexpr uint8_t kHtCapabilities = 45;
constexpr uint8_t kRsn = 48;
constexpr uint8_t kExtendedRates = 50;
constexpr uint8_t kHtOperation = 61;
constexpr uint8_t kExtendedCapabilities = 127;
constexpr uint8_t kVendorSpecific = 221;
constexpr uint8_t kExtension = 255;
// 拡張 IE（255）の中の番号
constexpr uint8_t kExtHeCapabilities = 35;
constexpr uint8_t kExtHeOperation = 36;
}  // namespace ie

// ビーコン（またはプローブ応答）のフレーム全体（ヘッダーから）を解析して out に書く。
// rssi と lastSeenScan は設定しない（呼び出し側で入れる）。DS が無ければ channel は 0。
// 管理フレームのビーコン／プローブ応答でない、または本体が短すぎるときは false。
// 長さが足りない IE（コピーの上限で切れたもの）があれば、そこで解析をやめる。
bool parseBeacon(const uint8_t* frame, size_t len, ApInfo& out);

// fixtures 用：ビーコンから個人や機器を特定できる情報を消す（frame をその場で書き換える）。
// - addr1〜3 を 02:00:00:00:00:id（ブロードキャストの addr1 はそのまま）
// - SSID を同じ長さの 'x'
// - 解析に使わない IE と、WPA/WMM 以外のベンダー IE（WPS の機器名・シリアル番号など）の中身を 0
// 長さは変えない。ビーコンでなければ何もせず false。
bool anonymizeBeacon(uint8_t* frame, size_t len, uint8_t id);

}  // namespace airscope
