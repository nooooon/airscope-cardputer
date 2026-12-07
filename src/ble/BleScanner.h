#pragma once
// P4 の BLE 画面用：BLE の受動スキャン（スキャン要求を送らない）で広告を受け、機器の数と種類を数える。
// BLE 画面を開いている間だけ動かす（その間は Wi-Fi の受信を止める）。
// アドレスは RAM 上の重複判定にだけ使い、シリアルにも出さない。機器名は読まない。

#include <atomic>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "collect/RingBuffer.h"
#include "core/ble_stats.h"

struct ble_gap_event;

namespace airscope {

// スキャンのコールバック → 解析タスクの受け渡し（1 つの広告）
struct BleAdvSlot {
  uint8_t addr[6];
  uint8_t addrType;
  int8_t rssi;
  uint8_t length;
  uint8_t data[params::kBleAdvMaxBytes];
};

struct BleSnapshot {
  bool running = false;  // スキャン中
  bool failed = false;   // 開始に失敗した
  uint32_t droppedAdv = 0;
  BleSummary summary;
};

class BleScanner {
 public:
  // 解析タスクとミューテックスを用意する（スキャンはまだ始めない）
  bool begin();

  // NimBLE を初期化して受動スキャンを始める／止めてメモリを返す（UI タスクから呼ぶ）
  bool start();
  void stop();

  // 一時停止（スキャンだけ止める。NimBLE は初期化したまま）
  void setPaused(bool paused);
  bool isPaused() const { return paused_.load(); }

  void snapshot(BleSnapshot& out) const;

 private:
  static int gapEvent(ble_gap_event* event, void* arg);
  static void taskEntry(void* arg);
  void run();
  bool startDiscovery();
  void stopDiscovery();

  static constexpr size_t kSlots = 64;

  TaskHandle_t task_ = nullptr;
  mutable StaticSemaphore_t mutexBuffer_;
  mutable SemaphoreHandle_t mutex_ = nullptr;
  BleSnapshot shared_;  // ミューテックスで守る

  std::atomic<bool> initialized_{false};
  std::atomic<bool> scanning_{false};
  std::atomic<bool> paused_{false};
  std::atomic<uint32_t> generation_{0};  // start のたびに増やす（解析タスクが表を消す合図）

  RingBuffer<BleAdvSlot, kSlots> ring_;  // NimBLE のホストタスク → 解析タスク

  // 解析タスクだけが触る
  BleDeviceTable table_;
  BleRate rate_;
  uint32_t appliedGeneration_ = 0;
};

}  // namespace airscope
