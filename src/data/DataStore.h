#pragma once
// 収集側が書き、UI 側がスナップショットを読む共有データ。ミューテックスで守る。

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "core/ap_info.h"
#include "core/finder.h"
#include "core/scoring.h"
#include "core/history.h"
#include "core/report.h"
#include "core/stats.h"

namespace airscope {

struct Snapshot {
  ApTable table;
  ChannelScores scores;
  uint32_t scanCount = 0;      // 完了したスキャンの回数
  uint16_t lastScanFound = 0;  // 直近のスキャンで見えた AP 数
  uint32_t lastScanMs = 0;     // 直近のスキャンが終わった時刻（millis）
  Report report;               // 総合判定と警告（P3）
  WaterfallHistory waterfall;  // 1 周（スキャン）ごとの履歴（P3）

  // 巡回受信（P2）のときだけ入る
  ChannelMetrics metrics[params::kChannelCount];  // index 0 が ch1
  bool sniffer = false;        // 巡回受信で集めているか（false はスキャン方式）
  uint8_t currentChannel = 0;  // 今滞在している ch（0 はまだ巡回していない）
  uint16_t dwellMs = 0;        // 1ch の滞在時間（今の周回で使っている値）
  uint16_t requestedDwellMs = 0;  // 選ばれている滞在時間（次の ch から反映）
  uint32_t droppedFrames = 0;  // リングバッファがあふれて捨てたフレーム数（起動からの合計）

  FinderState finder;          // AP 探索（P4）。探している AP の BSSID は持たない
};

class DataStore {
 public:
  bool begin();

  // 収集側：1 回のスキャンの結果をまとめて書く
  void update(const ApTable& table, const ChannelScores& scores, const Report& report,
              uint32_t scanCount, uint16_t lastScanFound, uint32_t nowMs);

  // 収集側（巡回受信）：1ch の滞在が終わるたびに書く。rounds は完了した周回数
  void updateSniffer(const ApTable& table, const ChannelScores& scores, const ChannelMetrics* metrics,
                     const Report& report, uint32_t rounds, uint16_t dwellMs, uint32_t droppedFrames,
                     uint32_t nowMs);

  // 収集側：1 周（スキャン）が終わったときに、ウォーターフォールに 1 行足す
  void pushWaterfall(const Report& report);

  // 収集側（巡回受信）：ch に滞在し始めたときに書く（トラフィック画面の ▼）
  void setCurrentChannel(uint8_t channel);

  // 収集側（巡回受信）：開始時と滞在時間を変えたときに書く
  void setSnifferDwell(uint16_t requestedDwellMs);

  // 収集側（AP 探索）：探索を始める（true）／やめる（false）ときに値を消す
  void resetFinder(bool active);

  // 収集側（AP 探索）：目標の AP のビーコンを受けるたびに書く
  void noteFinderRssi(int8_t rssi, uint32_t nowMs);

  // UI 側：現在の内容をコピーする
  void snapshot(Snapshot& out) const;

 private:
  mutable StaticSemaphore_t mutexBuffer_;
  mutable SemaphoreHandle_t mutex_ = nullptr;
  Snapshot data_;
};

}  // namespace airscope
