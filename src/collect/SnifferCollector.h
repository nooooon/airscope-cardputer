#pragma once
// P2 の収集：プロミスキャス受信で ch1〜13 を巡回し、ビーコン解析と ch ごとの集計を DataStore に書く。
// 受信するだけで、何も送信しない。

#include <atomic>

#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "collect/ICollector.h"
#include "collect/RingBuffer.h"
#include "core/ap_info.h"
#include "core/report.h"
#include "core/scoring.h"
#include "core/stations.h"
#include "core/stats.h"

namespace airscope {

// 受信コールバックがリングバッファに入れる 1 フレーム分
struct RxMeta {
  int8_t rssi;
  int8_t noise;
  uint8_t channel;
  uint8_t sigMode;
  uint8_t rate;
  uint8_t mcs;
  bool cwb40;
  bool sgi;
  uint32_t timestampUs;  // 受信時刻（rx_ctrl.timestamp、µs）
  uint16_t length;  // フレーム長（FCS 込み）
  uint16_t copied;  // data にコピーしたバイト数
};

template <size_t N>
struct RxSlot {
  RxMeta meta;
  uint8_t data[N];
};

class SnifferCollector : public ICollector {
 public:
  bool begin(DataStore& store) override;
  bool isReady() const override { return ready_.load(); }
  void setPaused(bool paused) override { paused_.store(paused); }
  bool isPaused() const override { return paused_.load(); }
  const char* modeLabel() const override { return finderWanted_.load() ? "FIND" : "RX"; }
  bool supportsDwell() const override { return true; }
  void setDwellMs(uint32_t ms) override;
  uint32_t dwellMs() const override { return requestedDwellMs_.load(); }
  bool supportsFinder() const override { return true; }
  void startFinder(const uint8_t* bssid, uint8_t channel) override;
  void stopFinder() override;
  bool suspendRadio() override;
  void resumeRadio() override;
  bool radioSuspended() const override { return suspendWanted_.load() && radioOff_.load(); }

 private:
  using BeaconSlot = RxSlot<params::kBeaconCopyBytes>;
  using FrameSlot = RxSlot<params::kFrameCopyBytes>;
  static constexpr size_t kBeaconSlots = 32;
  static constexpr size_t kFrameSlots = 256;

  static void rxCallback(void* buf, wifi_promiscuous_pkt_type_t type);
  static void taskEntry(void* arg);
  void run();
  bool setPromiscuous(bool on);
  bool configurePromiscuous();
  void syncFinder();
  bool handleSuspend();
  bool dwellOn(uint8_t channel, uint32_t dwellMs);
  void drain(uint8_t channel, DwellAccum& acc);
  void handleFrame(const RxMeta& meta, const uint8_t* data, uint8_t channel, DwellAccum& acc);
  void handleBeacon(const RxMeta& meta, const uint8_t* data, uint8_t channel);
  void publish();
  void finishRound();
  void resetHistory();
  uint32_t droppedFrames() const { return beaconRing_.dropped() + frameRing_.dropped(); }

  static SnifferCollector* instance_;

  DataStore* store_ = nullptr;
  TaskHandle_t task_ = nullptr;
  std::atomic<bool> paused_{false};
  std::atomic<bool> ready_{false};
  std::atomic<uint32_t> requestedDwellMs_{params::kDwellDefaultMs};
  uint32_t activeDwellMs_ = params::kDwellDefaultMs;
  bool promiscuousOn_ = false;

  // AP 探索：UI が目標を書き（短いクリティカルセクション）、収集タスクが syncFinder で取り込む
  portMUX_TYPE finderMux_ = portMUX_INITIALIZER_UNLOCKED;
  std::atomic<bool> finderWanted_{false};
  std::atomic<uint32_t> finderRequest_{0};  // 目標を変えるたびに増やす
  uint8_t requestedBssid_[6] = {};
  uint8_t requestedChannel_ = 0;
  // 収集タスクだけが触る
  bool finderActive_ = false;
  uint32_t appliedFinderRequest_ = 0;
  uint8_t finderBssid_[6] = {};  // RAM 上だけ（外に出さない）
  uint8_t finderChannel_ = 0;

  // BLE 画面の間は Wi-Fi を止める：UI が suspendWanted_ を立て、収集タスクが止めて radioOff_ を立てる
  std::atomic<bool> suspendWanted_{false};
  std::atomic<bool> radioOff_{false};

  // 受信コールバック（Wi-Fi タスク）→ 収集タスク
  RingBuffer<BeaconSlot, kBeaconSlots> beaconRing_;
  RingBuffer<FrameSlot, kFrameSlots> frameRing_;

  // 収集タスクだけが触る作業領域
  ApTable table_;
  ChannelScores scores_;
  ChannelHistory history_[params::kChannelCount];
  ChannelMetrics metrics_[params::kChannelCount];
  StationTable stations_;  // 端末の MAC（RAM 上の重複判定だけ。外には出さない）
  Report report_;
  uint32_t round_ = 1;            // 今の周回の番号（AP 表の期限切れに使う）
  uint32_t completedRounds_ = 0;  // 完了した周回数
#ifdef AIRSCOPE_MONITOR_LOG
  int64_t roundStartUs_ = 0;  // 周回の時間を測る（監視ログ用）
#endif
#ifdef AIRSCOPE_DUMP_BEACON
  bool dumped_[params::kChannelCount] = {};
#endif
};

}  // namespace airscope
