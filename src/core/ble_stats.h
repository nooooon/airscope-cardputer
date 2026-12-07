#pragma once
// BLE 機器の表と集計（docs/spec.md「計測ロジック 11」）。ハード非依存。
// アドレスは RAM 上の重複判定にだけ使い、外には出さない。

#include <cstddef>
#include <cstdint>

#include "ble_adv.h"
#include "params.h"

namespace airscope {

struct BleDevice {
  uint8_t addr[6];
  uint8_t addrType;
  BleKind kind;
  int8_t rssi;       // 最後に受けた RSSI
  uint32_t lastMs;   // 最後に受けた時刻（millis）
  uint32_t advCount;  // 受けた広告の数
};

struct BleDeviceTable {
  BleDevice devices[params::kBleMaxDevices];
  uint16_t count = 0;
};

// 広告を 1 つ記録する。新しい機器なら足す（満杯なら最も長く見えていない機器と入れ替える）。
// 種類は「不明」より具体的なものが分かれば更新する。
void noteBleAdvertisement(BleDeviceTable& table, const uint8_t* addr, uint8_t addrType, int8_t rssi,
                          BleKind kind, uint32_t nowMs);

// kBleExpireMs 以上見えていない機器を消す（millis の一周に強い）
void expireBleDevices(BleDeviceTable& table, uint32_t nowMs);

// RSSI の区分（0 が -50dBm 以上、kBleRssiBucketCount - 1 が -90dBm 未満）
size_t bleRssiBucket(int8_t rssi);

// 広告の頻度：kBleRateWindowMs ごとの数を指数移動平均にする
struct BleRate {
  bool started = false;
  bool hasValue = false;
  uint32_t windowStartMs = 0;
  uint32_t windowCount = 0;
  float perSec = 0.0f;

  void note(uint32_t nowMs);    // 広告を 1 つ数える
  void update(uint32_t nowMs);  // 区間が終わっていれば平均に入れる（広告が無くても呼ぶ）
};

struct BleSummary {
  uint16_t devices = 0;
  bool hasRate = false;
  float advPerSec = 0.0f;
  uint16_t rssiBuckets[params::kBleRssiBucketCount] = {};
  uint16_t kinds[kBleKindCount] = {};
};

void summarizeBle(const BleDeviceTable& table, const BleRate& rate, BleSummary& out);

}  // namespace airscope
