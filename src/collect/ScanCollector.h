#pragma once
// P1 の収集：パッシブスキャンを繰り返し、AP テーブルと混雑スコアを DataStore に書く。
// アクティブスキャン（プローブ要求の送信）は使わない。

#include <atomic>

#include <esp_event.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "collect/ICollector.h"
#include "core/ap_info.h"
#include "core/report.h"
#include "core/scoring.h"

namespace airscope {

class ScanCollector : public ICollector {
 public:
  bool begin(DataStore& store) override;
  void setPaused(bool paused) override { paused_.store(paused); }
  bool isPaused() const override { return paused_.load(); }
  bool isReady() const override { return ready_.load(); }
  const char* modeLabel() const override { return "SCAN"; }
  bool suspendRadio() override;
  void resumeRadio() override { suspendWanted_.store(false); }
  bool radioSuspended() const override { return suspendWanted_.load() && radioOff_.load(); }

 private:
  static void taskEntry(void* arg);
  static void onScanDone(void* arg, esp_event_base_t base, int32_t id, void* data);
  bool initWifi();
  void run();
  bool scanOnce(uint16_t& found);
  bool handleSuspend();

  DataStore* store_ = nullptr;
  TaskHandle_t task_ = nullptr;
  std::atomic<bool> paused_{false};
  std::atomic<bool> ready_{false};
  // BLE 画面の間は Wi-Fi を止める：UI が suspendWanted_ を立て、収集タスクが止めて radioOff_ を立てる
  std::atomic<bool> suspendWanted_{false};
  std::atomic<bool> radioOff_{false};
  // スキャン完了イベントの結果（0 が成功）。イベントハンドラが書き、収集タスクが読む
  std::atomic<uint32_t> lastScanStatus_{0};
  uint32_t scanIndex_ = 0;

  // 起動時に確保しておく作業領域
  wifi_ap_record_t records_[params::kMaxAps];
  ApInfo converted_[params::kMaxAps];
  ApTable table_;
  ChannelScores scores_;
  Report report_;
};

}  // namespace airscope
