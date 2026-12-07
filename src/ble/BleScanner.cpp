#include "BleScanner.h"

#include <Arduino.h>
#include <NimBLEDevice.h>

#include <cstring>

namespace airscope {

namespace {
constexpr const char* kTag = "BLE";
constexpr uint32_t kTaskStackSize = 4096;
constexpr UBaseType_t kTaskPriority = 2;
constexpr BaseType_t kTaskCore = 0;  // BLE 画面の間は Wi-Fi の収集タスクが止まっている
constexpr uint32_t kDrainIntervalMs = 50;
constexpr uint32_t kPublishIntervalMs = 500;
constexpr size_t kMaxDrainPerCall = 256;
// 受動スキャンの間隔と窓（0.625ms 単位）。窓 = 間隔でほぼ休まず受ける
constexpr uint16_t kScanInterval = 160;  // 100ms
constexpr uint16_t kScanWindow = 160;
}  // namespace

bool BleScanner::begin() {
  mutex_ = xSemaphoreCreateMutexStatic(&mutexBuffer_);
  if (mutex_ == nullptr) return false;
  const BaseType_t created =
      xTaskCreatePinnedToCore(taskEntry, "ble", kTaskStackSize, this, kTaskPriority, &task_, kTaskCore);
  return created == pdPASS;
}

bool BleScanner::start() {
  generation_.fetch_add(1);
  paused_.store(false);
  if (!initialized_.load()) {
    NimBLEDevice::init("");
    initialized_.store(true);
    Serial.printf("[%s] NimBLE を初期化（空きヒープ %u）\n", kTag, static_cast<unsigned>(ESP.getFreeHeap()));
  }
  const bool ok = startDiscovery();
  xSemaphoreTake(mutex_, portMAX_DELAY);
  shared_ = BleSnapshot{};
  shared_.running = ok;
  shared_.failed = !ok;
  xSemaphoreGive(mutex_);
  return ok;
}

void BleScanner::stop() {
  stopDiscovery();
  if (initialized_.exchange(false)) {
    NimBLEDevice::deinit(true);
    Serial.printf("[%s] NimBLE を終了（空きヒープ %u）\n", kTag, static_cast<unsigned>(ESP.getFreeHeap()));
  }
  xSemaphoreTake(mutex_, portMAX_DELAY);
  shared_.running = false;
  xSemaphoreGive(mutex_);
}

void BleScanner::setPaused(bool paused) {
  if (!initialized_.load()) return;
  paused_.store(paused);
  bool ok = true;
  if (paused) {
    stopDiscovery();
  } else {
    ok = startDiscovery();  // 開始に失敗していたときも、ここでやり直す
  }
  xSemaphoreTake(mutex_, portMAX_DELAY);
  shared_.failed = !ok;
  shared_.running = !paused && ok;
  xSemaphoreGive(mutex_);
  Serial.printf("[%s] スキャンを%s\n", kTag, paused ? "一時停止" : "再開");
}

bool BleScanner::startDiscovery() {
  if (scanning_.load()) return true;
  ble_gap_disc_params params = {};
  params.itvl = kScanInterval;
  params.window = kScanWindow;
  params.filter_policy = 0;
  params.limited = 0;
  params.passive = 1;            // 受動スキャン：スキャン要求を送らない
  params.filter_duplicates = 0;  // 同じ機器の広告も全部受けて、頻度を数える
  const int rc = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, BLE_HS_FOREVER, &params, &BleScanner::gapEvent, this);
  if (rc != 0) {
    Serial.printf("[%s] スキャンの開始に失敗: %d\n", kTag, rc);
    return false;
  }
  scanning_.store(true);
  Serial.printf("[%s] 受動スキャンを開始\n", kTag);
  return true;
}

void BleScanner::stopDiscovery() {
  if (!scanning_.exchange(false)) return;
  ble_gap_disc_cancel();
}

// NimBLE のホストタスクから呼ばれる。リングバッファにコピーするだけ（malloc・ログ・ロックをしない）
int BleScanner::gapEvent(ble_gap_event* event, void* arg) {
  auto* self = static_cast<BleScanner*>(arg);
  if (self == nullptr || event == nullptr || event->type != BLE_GAP_EVENT_DISC) return 0;
  const ble_gap_disc_desc& d = event->disc;
  BleAdvSlot* slot = self->ring_.acquire();
  if (slot == nullptr) return 0;  // 満杯：捨てる（数はリングが数える）
  std::memcpy(slot->addr, d.addr.val, sizeof(slot->addr));
  slot->addrType = d.addr.type;
  slot->rssi = d.rssi;
  const size_t n = d.length_data < sizeof(slot->data) ? d.length_data : sizeof(slot->data);
  slot->length = static_cast<uint8_t>(n);
  if (n > 0 && d.data != nullptr) std::memcpy(slot->data, d.data, n);
  self->ring_.commit();
  return 0;
}

void BleScanner::taskEntry(void* arg) { static_cast<BleScanner*>(arg)->run(); }

void BleScanner::run() {
  uint32_t lastPublishMs = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(kDrainIntervalMs));
    const uint32_t now = millis();
    const uint32_t gen = generation_.load();
    if (gen != appliedGeneration_) {
      // スキャンをやり直した：前の表と、たまっている広告を捨てる
      appliedGeneration_ = gen;
      table_.count = 0;
      rate_ = BleRate{};
      ring_.discardAll();
    }
    if (!scanning_.load()) {
      ring_.discardAll();
      continue;
    }
    rate_.update(now);
    for (size_t handled = 0; handled < kMaxDrainPerCall; ++handled) {
      const BleAdvSlot* s = ring_.front();
      if (s == nullptr) break;
      BleAdvInfo info;
      parseAdvertisement(s->data, s->length, info);  // 中身は種類を決めるのに使ったら捨てる
      noteBleAdvertisement(table_, s->addr, s->addrType, s->rssi, classifyBle(info), now);
      rate_.note(now);
      ring_.pop();
    }
    if (now - lastPublishMs >= kPublishIntervalMs) {
      lastPublishMs = now;
      expireBleDevices(table_, now);
      BleSummary summary;
      summarizeBle(table_, rate_, summary);
      xSemaphoreTake(mutex_, portMAX_DELAY);
      shared_.summary = summary;
      shared_.running = scanning_.load();
      shared_.droppedAdv = ring_.dropped();
      xSemaphoreGive(mutex_);
    }
  }
}

void BleScanner::snapshot(BleSnapshot& out) const {
  xSemaphoreTake(mutex_, portMAX_DELAY);
  out = shared_;
  xSemaphoreGive(mutex_);
}

}  // namespace airscope
