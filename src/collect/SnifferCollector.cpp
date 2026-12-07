#include "SnifferCollector.h"

#include <Arduino.h>
#include <esp_timer.h>

#include <cstring>

#include "collect/WifiInit.h"
#include "core/airtime.h"
#include "core/ap_table.h"
#include "core/ap_traffic.h"
#include "core/frame_parser.h"
#include "core/ie_parser.h"
#include "data/DataStore.h"

namespace airscope {

namespace {

constexpr const char* kTag = "RX";
constexpr uint32_t kTaskStackSize = 6144;
constexpr UBaseType_t kTaskPriority = 2;
constexpr BaseType_t kCollectCore = 0;
constexpr uint32_t kPausePollMs = 100;
constexpr uint32_t kDrainIntervalMs = 10;
constexpr uint32_t kRetryMs = 1000;  // 受信の開始に失敗したときの再試行間隔
constexpr uint32_t kSuspendWaitMs = 3000;  // BLE に譲るとき、Wi-Fi が止まるのを待つ上限
constexpr uint32_t kSuspendPollMs = 10;
#ifdef AIRSCOPE_DUMP_BEACON
constexpr uint32_t kDumpLineDelayMs = 5;  // ダンプ 1 行ごとの待ち時間
#endif
// 1 回の読み出しで処理する上限（受信が多すぎても滞在時間の計測を遅らせないため）
constexpr size_t kMaxDrainPerCall = 512;

template <typename Ring>
void pushFrame(Ring& ring, const wifi_pkt_rx_ctrl_t& rc, const uint8_t* payload, uint16_t length) {
  auto* slot = ring.acquire();
  if (slot == nullptr) return;  // 満杯：捨てる（数はリングが数える）
  RxMeta& m = slot->meta;
  m.rssi = static_cast<int8_t>(rc.rssi);
  m.noise = static_cast<int8_t>(rc.noise_floor);
  m.channel = static_cast<uint8_t>(rc.channel);
  m.sigMode = static_cast<uint8_t>(rc.sig_mode);
  m.rate = static_cast<uint8_t>(rc.rate);
  m.mcs = static_cast<uint8_t>(rc.mcs);
  m.cwb40 = rc.cwb != 0;
  m.sgi = rc.sgi != 0;
  m.timestampUs = rc.timestamp;
  m.length = length;
  const size_t n = length < sizeof(slot->data) ? length : sizeof(slot->data);
  m.copied = static_cast<uint16_t>(n);
  std::memcpy(slot->data, payload, n);
  ring.commit();
}

bool inRange(uint8_t ch) { return ch >= params::kMinChannel && ch <= params::kMaxChannel; }

}  // namespace

SnifferCollector* SnifferCollector::instance_ = nullptr;

bool SnifferCollector::begin(DataStore& store) {
  store_ = &store;
  instance_ = this;
  store_->setSnifferDwell(static_cast<uint16_t>(requestedDwellMs_.load()));
  if (!initWifiStation(kTag)) return false;
  if (!configurePromiscuous()) return false;

  const BaseType_t created = xTaskCreatePinnedToCore(taskEntry, "sniff", kTaskStackSize, this,
                                                     kTaskPriority, &task_, kCollectCore);
  if (created != pdPASS) {
    Serial.printf("[%s] タスクの作成に失敗\n", kTag);
    return false;
  }
  ready_.store(true);
  return true;
}

bool SnifferCollector::configurePromiscuous() {
  // 管理・制御・データを受ける。制御フレームは全部（ACK・RTS・CTS・BlockAck の Duration を使う）
  wifi_promiscuous_filter_t filter = {};
  filter.filter_mask =
      WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_CTRL | WIFI_PROMIS_FILTER_MASK_DATA;
  wifi_promiscuous_filter_t ctrlFilter = {};
  ctrlFilter.filter_mask = WIFI_PROMIS_CTRL_FILTER_MASK_ALL;
  if (esp_wifi_set_promiscuous_filter(&filter) != ESP_OK ||
      esp_wifi_set_promiscuous_ctrl_filter(&ctrlFilter) != ESP_OK ||
      esp_wifi_set_promiscuous_rx_cb(&SnifferCollector::rxCallback) != ESP_OK) {
    Serial.printf("[%s] 受信の設定に失敗\n", kTag);
    return false;
  }
  return true;
}

void SnifferCollector::startFinder(const uint8_t* bssid, uint8_t channel) {
  if (bssid == nullptr || !inRange(channel)) return;
  portENTER_CRITICAL(&finderMux_);
  std::memcpy(requestedBssid_, bssid, sizeof(requestedBssid_));
  requestedChannel_ = channel;
  portEXIT_CRITICAL(&finderMux_);
  finderRequest_.fetch_add(1);
  finderWanted_.store(true);
}

void SnifferCollector::stopFinder() { finderWanted_.store(false); }

// 収集タスク：UI からの AP 探索の開始・停止を取り込む
void SnifferCollector::syncFinder() {
  const bool wanted = finderWanted_.load();
  const uint32_t request = finderRequest_.load();
  if (wanted && (!finderActive_ || request != appliedFinderRequest_)) {
    portENTER_CRITICAL(&finderMux_);
    std::memcpy(finderBssid_, requestedBssid_, sizeof(finderBssid_));
    finderChannel_ = requestedChannel_;
    portEXIT_CRITICAL(&finderMux_);
    appliedFinderRequest_ = request;
    finderActive_ = true;
    store_->resetFinder(true);
    Serial.printf("[%s] AP 探索を開始 ch%u\n", kTag, static_cast<unsigned>(finderChannel_));
  } else if (!wanted && finderActive_) {
    finderActive_ = false;
    store_->resetFinder(false);
    Serial.printf("[%s] AP 探索を終了、巡回を再開\n", kTag);
  }
}

bool SnifferCollector::suspendRadio() {
  suspendWanted_.store(true);
  for (uint32_t waited = 0; waited < kSuspendWaitMs; waited += kSuspendPollMs) {
    if (radioOff_.load()) return true;
    vTaskDelay(pdMS_TO_TICKS(kSuspendPollMs));
  }
  return radioOff_.load();
}

void SnifferCollector::resumeRadio() { suspendWanted_.store(false); }

// 収集タスク：BLE に譲るために Wi-Fi を止める／再開する。止めている間は true を返す
bool SnifferCollector::handleSuspend() {
  if (suspendWanted_.load()) {
    if (!radioOff_.load()) {
      if (promiscuousOn_) setPromiscuous(false);
      // メモリを BLE に回すため、止めるだけでなくドライバーも解放する
      esp_err_t err = esp_wifi_stop();
      if (err == ESP_OK) err = esp_wifi_deinit();
      if (err != ESP_OK) Serial.printf("[%s] Wi-Fi の停止に失敗: %d\n", kTag, err);
      Serial.printf("[%s] BLE のために Wi-Fi を停止（空きヒープ %u）\n", kTag,
                    static_cast<unsigned>(ESP.getFreeHeap()));
      radioOff_.store(true);
    }
    return true;
  }
  if (radioOff_.load()) {
    // ドライバーを初期化し直し、国設定と受信の設定もやり直す
    if (!initWifiStation(kTag) || !configurePromiscuous()) {
      // ステータスバーを ERR にする（受信を始められたら setPromiscuous が戻す）
      if (ready_.exchange(false)) Serial.printf("[%s] Wi-Fi の再開に失敗（再試行します）\n", kTag);
      esp_wifi_stop();
      esp_wifi_deinit();
      vTaskDelay(pdMS_TO_TICKS(kRetryMs));
      return true;  // 次の周期でやり直す
    }
    radioOff_.store(false);
    Serial.printf("[%s] Wi-Fi を再開\n", kTag);
  }
  return false;
}

void SnifferCollector::setDwellMs(uint32_t ms) {
  if (ms < params::kDwellOptionsMs[0]) ms = params::kDwellOptionsMs[0];
  const uint32_t maxMs = params::kDwellOptionsMs[params::kDwellOptionCount - 1];
  if (ms > maxMs) ms = maxMs;
  requestedDwellMs_.store(ms);
  if (store_ != nullptr) store_->setSnifferDwell(static_cast<uint16_t>(ms));
}

// Wi-Fi タスクから呼ばれる。リングバッファにコピーするだけ（malloc・ログ・ロック・描画をしない）
void SnifferCollector::rxCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  SnifferCollector* self = instance_;
  if (self == nullptr || buf == nullptr || type == WIFI_PKT_MISC) return;
  const auto* pkt = static_cast<const wifi_promiscuous_pkt_t*>(buf);
  const wifi_pkt_rx_ctrl_t& rc = pkt->rx_ctrl;
  const uint16_t length = static_cast<uint16_t>(rc.sig_len);
  if (length == 0) return;
  if (type == WIFI_PKT_MGMT && isBeaconFrameControl(pkt->payload[0])) {
    pushFrame(self->beaconRing_, rc, pkt->payload, length);
  } else {
    pushFrame(self->frameRing_, rc, pkt->payload, length);
  }
}

void SnifferCollector::taskEntry(void* arg) { static_cast<SnifferCollector*>(arg)->run(); }

bool SnifferCollector::setPromiscuous(bool on) {
  const esp_err_t err = esp_wifi_set_promiscuous(on);
  if (err != ESP_OK) {
    // 開始に失敗したらステータスバーを ERR にする（ログは失敗し始めたときだけ）
    if (!on && ready_.load()) {
      Serial.printf("[%s] 受信の停止に失敗: %d\n", kTag, err);
    } else if (on && ready_.exchange(false)) {
      Serial.printf("[%s] 受信の開始に失敗: %d（再試行します）\n", kTag, err);
    }
    return false;
  }
  promiscuousOn_ = on;
  if (on && !ready_.exchange(true)) {
    Serial.printf("[%s] 受信を開始\n", kTag);
  }
  return true;
}

void SnifferCollector::run() {
  uint8_t channel = params::kMinChannel;
  for (;;) {
    if (handleSuspend()) {
      vTaskDelay(pdMS_TO_TICKS(kPausePollMs));
      continue;
    }
    syncFinder();
    if (paused_.load()) {
      if (promiscuousOn_) setPromiscuous(false);
      vTaskDelay(pdMS_TO_TICKS(kPausePollMs));
      continue;
    }
    if (!promiscuousOn_ && !setPromiscuous(true)) {
      vTaskDelay(pdMS_TO_TICKS(kRetryMs));
      continue;
    }
    const uint32_t wanted = requestedDwellMs_.load();
    if (wanted != activeDwellMs_) {
      activeDwellMs_ = wanted;
      resetHistory();  // 滞在時間が違う値を平均しない
    }
    if (finderActive_) {
      // AP 探索中：目標の ch に留まる（周回とウォーターフォールは進めない）
      if (dwellOn(finderChannel_, activeDwellMs_)) publish();
      continue;
    }
    if (!dwellOn(channel, activeDwellMs_)) continue;  // 一時停止で中断：同じ ch からやり直す
    publish();
    if (channel == params::kMaxChannel) {
      finishRound();
      channel = params::kMinChannel;
    } else {
      ++channel;
    }
  }
}

bool SnifferCollector::dwellOn(uint8_t channel, uint32_t dwellMs) {
  const esp_err_t err = esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
  if (err != ESP_OK) {
    Serial.printf("[%s] ch%u への切り替えに失敗: %d\n", kTag, static_cast<unsigned>(channel), err);
  }
  store_->setCurrentChannel(channel);
  // 切り替え前に受けたフレームと、一時停止で中断した滞在の数は捨てる
  beaconRing_.discardAll();
  frameRing_.discardAll();
  discardApDwell(table_);

  DwellAccum acc;
  const int64_t start = esp_timer_get_time();
  const int64_t end = start + static_cast<int64_t>(dwellMs) * 1000;
  while (esp_timer_get_time() < end) {
    // 一時停止・BLE への切り替え・AP 探索の開始や終了で中断する
    if (paused_.load() || suspendWanted_.load() || finderWanted_.load() != finderActive_ ||
        (finderActive_ && finderRequest_.load() != appliedFinderRequest_)) {
      return false;
    }
    drain(channel, acc);
    vTaskDelay(pdMS_TO_TICKS(kDrainIntervalMs));
  }
  drain(channel, acc);
  acc.dwellUs = static_cast<uint32_t>(esp_timer_get_time() - start);
  finishApDwell(table_, channel, acc.dwellUs);

  const size_t i = channel - params::kMinChannel;
  history_[i].push(acc);
  metrics_[i] = computeMetrics(history_[i]);
  return true;
}

void SnifferCollector::drain(uint8_t channel, DwellAccum& acc) {
  size_t handled = 0;
  while (handled < kMaxDrainPerCall) {
    const BeaconSlot* s = beaconRing_.front();
    if (s == nullptr) break;
    handleFrame(s->meta, s->data, channel, acc);
    handleBeacon(s->meta, s->data, channel);
    beaconRing_.pop();
    ++handled;
  }
  while (handled < kMaxDrainPerCall) {
    const FrameSlot* s = frameRing_.front();
    if (s == nullptr) break;
    handleFrame(s->meta, s->data, channel, acc);
    frameRing_.pop();
    ++handled;
  }
}

void SnifferCollector::handleFrame(const RxMeta& meta, const uint8_t* data, uint8_t channel,
                                   DwellAccum& acc) {
  if (meta.channel != channel) return;  // 前の ch で受けたもの
  const FrameHeader header = parseFrameHeader(data, meta.copied);
  RxRate rate;
  rate.sigMode = meta.sigMode;
  rate.rate = meta.rate;
  rate.mcs = meta.mcs;
  rate.cwb40 = meta.cwb40;
  rate.sgi = meta.sgi;
  RxFrameInfo info;
  info.lengthBytes = meta.length;
  info.airtimeUs = airtimeUs(rate, meta.length);
  info.noiseFloor = meta.noise;
  info.rxTimeUs = meta.timestampUs;
  info.is11bRate = is11bRate(rate);
  addFrame(acc, header, info);
  accountDataFrame(table_, stations_, header, meta.length, channel, round_);
}

void SnifferCollector::handleBeacon(const RxMeta& meta, const uint8_t* data, uint8_t channel) {
  if (meta.channel != channel) return;
  // FCS（末尾 4 バイト）を IE として読まないよう除く
  const size_t len = frameLengthWithoutFcs(meta.length, meta.copied);
  ApInfo ap;
  if (!parseBeacon(data, len, ap)) return;
  if (ap.channel == 0) ap.channel = channel;
  if (!inRange(ap.channel)) return;
  ap.rssi = meta.rssi;
  // 隣の ch から漏れて聞こえたビーコンでは RSSI を更新しない
  upsertAp(table_, ap, round_, ap.channel == channel);
  if (finderActive_ && ap.channel == channel &&
      std::memcmp(ap.bssid, finderBssid_, sizeof(finderBssid_)) == 0) {
    store_->noteFinderRssi(meta.rssi, millis());
  }

#ifdef AIRSCOPE_DUMP_BEACON
  // fixtures 用：ch ごとに 1 つだけ、MAC・SSID・機器情報を消してから 16 進で出す
  const size_t i = channel - params::kMinChannel;
  if (!dumped_[i]) {
    dumped_[i] = true;
    uint8_t copy[params::kBeaconCopyBytes];
    std::memcpy(copy, data, len);
    if (anonymizeBeacon(copy, len, static_cast<uint8_t>(channel))) {
      // 出すのは FCS を除いた部分だけ
      Serial.printf("[DUMP] ch=%u len=%u bytes=%u rssi=%d\n", static_cast<unsigned>(channel),
                    static_cast<unsigned>(meta.length), static_cast<unsigned>(len), meta.rssi);
      // USB シリアルの送信バッファがあふれて欠けないよう、32 バイトずつ 1 行にまとめて少し待つ
      constexpr char kPrefix[] = "[DUMP] ";
      char line[sizeof(kPrefix) - 1 + 32 * 2 + 2];
      for (size_t k = 0; k < len; k += 32) {
        std::memcpy(line, kPrefix, sizeof(kPrefix) - 1);
        size_t n = sizeof(kPrefix) - 1;
        for (size_t j = k; j < len && j < k + 32; ++j) {
          n += snprintf(line + n, sizeof(line) - n, "%02x", copy[j]);
        }
        line[n++] = '\n';
        Serial.write(reinterpret_cast<const uint8_t*>(line), n);
        vTaskDelay(pdMS_TO_TICKS(kDumpLineDelayMs));
      }
    }
  }
#endif
}

void SnifferCollector::publish() {
  updateStationCounts(table_, stations_);
  computeChannelScores(table_, scores_);
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    metrics_[i].bssLoadPct = channelBssLoadPct(table_, static_cast<uint8_t>(i + params::kMinChannel));
  }
  computeReport(scores_, metrics_, table_, report_);
  store_->updateSniffer(table_, scores_, metrics_, report_, completedRounds_,
                        static_cast<uint16_t>(activeDwellMs_), droppedFrames(), millis());
}

void SnifferCollector::finishRound() {
  expireAps(table_, round_);
  expireStations(stations_, round_);
  store_->pushWaterfall(report_);  // ch13 の publish の後なので、この周の判定が入っている
  ++round_;
  ++completedRounds_;

  float totalPps = 0.0f;
  for (const ChannelMetrics& m : metrics_) totalPps += m.packetsPerSec;
  // 監視ログ（AIRSCOPE_MONITOR_LOG）では周回時間を同じ行の末尾に足す
  // （2 行続けて出すと USB シリアルの送信が追いつかず、行の途中が欠けることがあったため）
  char extra[64] = "";
#ifdef AIRSCOPE_MONITOR_LOG
  const int64_t now = esp_timer_get_time();
  if (roundStartUs_ != 0) {
    snprintf(extra, sizeof(extra), " 周回時間 %u ms 滞在 %u ms",
             static_cast<unsigned>((now - roundStartUs_) / 1000), static_cast<unsigned>(activeDwellMs_));
  }
  roundStartUs_ = now;
#endif
  // SSID や MAC はログに出さない
  Serial.printf("[%s] 周回 #%u APs=%u 端末=%u 合計 %.0f pkt/s 捨てた数 %u 推奨 ch%u 警告 0x%02x%s\n", kTag,
                static_cast<unsigned>(completedRounds_), static_cast<unsigned>(table_.count),
                static_cast<unsigned>(stations_.count), totalPps,
                static_cast<unsigned>(droppedFrames()), static_cast<unsigned>(report_.recommended),
                static_cast<unsigned>(report_.warnings), extra);
}

void SnifferCollector::resetHistory() {
  for (ChannelHistory& h : history_) h.clear();
  for (ChannelMetrics& m : metrics_) m = ChannelMetrics{};
}

}  // namespace airscope
