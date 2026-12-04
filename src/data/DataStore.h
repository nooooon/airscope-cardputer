#pragma once
// 収集側が書き、UI 側がスナップショットを読む共有データ。ミューテックスで守る。

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "core/ap_info.h"
#include "core/scoring.h"

namespace airscope {

struct Snapshot {
  ApTable table;
  ChannelScores scores;
  uint32_t scanCount = 0;      // 完了したスキャンの回数
  uint16_t lastScanFound = 0;  // 直近のスキャンで見えた AP 数
  uint32_t lastScanMs = 0;     // 直近のスキャンが終わった時刻（millis）
};

class DataStore {
 public:
  bool begin();

  // 収集側：1 回のスキャンの結果をまとめて書く
  void update(const ApTable& table, const ChannelScores& scores, uint32_t scanCount,
              uint16_t lastScanFound, uint32_t nowMs);

  // UI 側：現在の内容をコピーする
  void snapshot(Snapshot& out) const;

 private:
  mutable StaticSemaphore_t mutexBuffer_;
  mutable SemaphoreHandle_t mutex_ = nullptr;
  Snapshot data_;
};

}  // namespace airscope
