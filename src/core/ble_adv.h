#pragma once
// BLE の広告データ（AD 構造）の解析と種類分け（docs/spec.md「計測ロジック 11」）。
// 種類を決めるのに必要な AD 構造だけを読む。中身は保存しない。ハード非依存。

#include <cstddef>
#include <cstdint>

namespace airscope {

// 機器の種類（BLE 画面の内訳）
enum class BleKind : uint8_t {
  AppleDevice,  // Apple の端末（iPhone・Mac・AirPods など）
  Tracker,      // 探す・タグ（Apple Find My、Tile、Galaxy SmartTag など）
  Beacon,       // ビーコン（iBeacon、Eddystone）
  Microsoft,
  Google,       // Google（Fast Pair など）
  Samsung,
  OtherMaker,   // 会社 ID だけ分かる、その他のメーカー
  Unknown,      // 手がかりなし
  Count,
};
constexpr size_t kBleKindCount = static_cast<size_t>(BleKind::Count);

// AD 構造の種類（Bluetooth Assigned Numbers）
namespace ad {
constexpr uint8_t kFlags = 0x01;
constexpr uint8_t kUuid16Incomplete = 0x02;
constexpr uint8_t kUuid16Complete = 0x03;
constexpr uint8_t kTxPower = 0x0A;
constexpr uint8_t kServiceData16 = 0x16;
constexpr uint8_t kManufacturer = 0xFF;
}  // namespace ad

// 会社 ID（Bluetooth Assigned Numbers）
namespace company {
constexpr uint16_t kApple = 0x004C;
constexpr uint16_t kMicrosoft = 0x0006;
constexpr uint16_t kSamsung = 0x0075;
constexpr uint16_t kGoogle = 0x00E0;
}  // namespace company

// 16bit のサービス UUID
namespace uuid16 {
constexpr uint16_t kEddystone = 0xFEAA;
constexpr uint16_t kGoogleFastPair = 0xFE2C;
constexpr uint16_t kTileA = 0xFEED;
constexpr uint16_t kTileB = 0xFEEC;
constexpr uint16_t kSamsungSmartTag = 0xFD5A;
}  // namespace uuid16

// Apple の Manufacturer Specific Data の先頭のサブタイプ
namespace apple {
constexpr uint8_t kIBeacon = 0x02;
constexpr uint8_t kFindMy = 0x12;  // 探す（オフライン検索、AirTag など）
}  // namespace apple

constexpr size_t kMaxBleServiceUuids = 4;

struct BleAdvInfo {
  bool hasFlags = false;
  uint8_t flags = 0;
  bool hasCompany = false;
  uint16_t companyId = 0;
  bool hasAppleType = false;
  uint8_t appleType = 0;
  uint8_t serviceUuidCount = 0;  // 16bit のサービス UUID（Service Data の UUID も含む）
  uint16_t serviceUuids[kMaxBleServiceUuids] = {};
  bool hasTxPower = false;
  int8_t txPower = 0;
};

// data（長さ len）の AD 構造をたどって out に入れる。
// 長さ 0 の AD（残りは埋め草）で止まる。AD がデータの外にはみ出していたら、そこまでの結果で false を返す。
bool parseAdvertisement(const uint8_t* data, size_t len, BleAdvInfo& out);

// 解析結果から種類を決める
BleKind classifyBle(const BleAdvInfo& info);

}  // namespace airscope
