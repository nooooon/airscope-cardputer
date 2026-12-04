#include "ScanCollector.h"

#include <Arduino.h>
#include <esp_netif.h>

#include <cstring>

#include "core/ap_table.h"
#include "data/DataStore.h"

namespace airscope {

namespace {

constexpr uint32_t kTaskStackSize = 4096;
constexpr UBaseType_t kTaskPriority = 2;
constexpr BaseType_t kCollectCore = 0;
constexpr uint32_t kPausePollMs = 100;
// スキャン完了を待つ上限（全 ch の滞在時間＋余裕）
constexpr uint32_t kScanTimeoutMs = params::kScanPassiveMsPerChannel * params::kChannelCount + 3000;

Security toSecurity(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return Security::Open;
    case WIFI_AUTH_WEP: return Security::Wep;
    case WIFI_AUTH_WPA_PSK: return Security::Wpa;
    case WIFI_AUTH_WPA2_PSK: return Security::Wpa2;
    case WIFI_AUTH_WPA_WPA2_PSK: return Security::WpaWpa2;
    case WIFI_AUTH_ENTERPRISE: return Security::Enterprise;
    case WIFI_AUTH_WPA3_PSK: return Security::Wpa3;
    case WIFI_AUTH_WPA2_WPA3_PSK: return Security::Wpa2Wpa3;
    case WIFI_AUTH_WAPI_PSK: return Security::Wapi;
    case WIFI_AUTH_WPA3_ENT_192: return Security::Enterprise;
    default: return Security::Unknown;
  }
}

SecondChannel toSecondChannel(wifi_second_chan_t second) {
  switch (second) {
    case WIFI_SECOND_CHAN_ABOVE: return SecondChannel::Above;
    case WIFI_SECOND_CHAN_BELOW: return SecondChannel::Below;
    default: return SecondChannel::None;
  }
}

void convert(const wifi_ap_record_t& r, ApInfo& out) {
  out = ApInfo{};
  std::memcpy(out.ssid, r.ssid, sizeof(out.ssid) - 1);
  out.ssid[sizeof(out.ssid) - 1] = '\0';
  std::memcpy(out.bssid, r.bssid, sizeof(out.bssid));
  out.channel = r.primary;
  out.rssi = r.rssi;
  out.second = toSecondChannel(r.second);
  out.security = toSecurity(r.authmode);
  out.phyB = r.phy_11b;
  out.phyG = r.phy_11g;
  out.phyN = r.phy_11n;
}

bool okOrAlready(esp_err_t err) { return err == ESP_OK || err == ESP_ERR_INVALID_STATE; }

}  // namespace

bool ScanCollector::begin(DataStore& store) {
  store_ = &store;
  if (!initWifi()) {
    return false;
  }
  const BaseType_t created = xTaskCreatePinnedToCore(taskEntry, "scan", kTaskStackSize, this,
                                                     kTaskPriority, &task_, kCollectCore);
  if (created != pdPASS) {
    Serial.println("[SCAN] タスクの作成に失敗");
    return false;
  }
  ready_.store(true);
  return true;
}

bool ScanCollector::initWifi() {
  if (!okOrAlready(esp_netif_init()) || !okOrAlready(esp_event_loop_create_default())) {
    Serial.println("[SCAN] ネットワーク初期化に失敗");
    return false;
  }
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  esp_err_t err = esp_wifi_init(&cfg);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] esp_wifi_init 失敗: %d\n", err);
    return false;
  }
  err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] 保存先の設定に失敗: %d\n", err);
    return false;
  }
  err = esp_wifi_set_mode(WIFI_MODE_STA);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] STA モードの設定に失敗: %d\n", err);
    return false;
  }

  // 国設定：日本（ch1〜13）
  wifi_country_t country = {};
  country.cc[0] = 'J';
  country.cc[1] = 'P';
  country.cc[2] = ' ';
  country.schan = params::kMinChannel;
  country.nchan = params::kChannelCount;
  country.policy = WIFI_COUNTRY_POLICY_MANUAL;
  err = esp_wifi_set_country(&country);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] 国設定に失敗: %d\n", err);
    return false;
  }

  err = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, &ScanCollector::onScanDone, this);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] イベント登録に失敗: %d\n", err);
    return false;
  }
  err = esp_wifi_start();
  if (err != ESP_OK) {
    Serial.printf("[SCAN] esp_wifi_start 失敗: %d\n", err);
    return false;
  }
  return true;
}

void ScanCollector::onScanDone(void* arg, esp_event_base_t, int32_t, void* data) {
  auto* self = static_cast<ScanCollector*>(arg);
  const auto* done = static_cast<const wifi_event_sta_scan_done_t*>(data);
  self->lastScanStatus_.store(done != nullptr ? done->status : 1);
  if (self->task_ != nullptr) {
    xTaskNotifyGive(self->task_);
  }
}

void ScanCollector::taskEntry(void* arg) { static_cast<ScanCollector*>(arg)->run(); }

bool ScanCollector::scanOnce(uint16_t& found) {
  wifi_scan_config_t sc = {};
  sc.channel = 0;  // 全 ch
  sc.show_hidden = true;
  sc.scan_type = WIFI_SCAN_TYPE_PASSIVE;
  sc.scan_time.passive = params::kScanPassiveMsPerChannel;

  ulTaskNotifyTake(pdTRUE, 0);  // 古い通知を捨てる
  esp_err_t err = esp_wifi_scan_start(&sc, false);
  if (err != ESP_OK) {
    Serial.printf("[SCAN] スキャン開始に失敗: %d\n", err);
    return false;
  }
  if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kScanTimeoutMs)) == 0) {
    Serial.println("[SCAN] スキャンがタイムアウト");
    esp_wifi_scan_stop();
    return false;
  }

  uint16_t total = 0;
  esp_wifi_scan_get_ap_num(&total);
  uint16_t n = params::kMaxAps;
  err = esp_wifi_scan_get_ap_records(&n, records_);  // 内部の結果はここで解放される
  const uint32_t status = lastScanStatus_.load();
  if (status != 0) {
    // 失敗したスキャンの結果は使わない（AP が「見えなかった」扱いにならないように）
    Serial.printf("[SCAN] スキャンが失敗: status=%u\n", static_cast<unsigned>(status));
    return false;
  }
  if (err != ESP_OK) {
    Serial.printf("[SCAN] 結果の取得に失敗: %d\n", err);
    return false;
  }
  for (uint16_t i = 0; i < n; ++i) {
    convert(records_[i], converted_[i]);
  }
  found = total;
  ++scanIndex_;
  mergeScan(table_, converted_, n, scanIndex_);
  computeChannelScores(table_, scores_);
  return true;
}

void ScanCollector::run() {
  for (;;) {
    if (paused_.load()) {
      vTaskDelay(pdMS_TO_TICKS(kPausePollMs));
      continue;
    }
    uint16_t found = 0;
    if (scanOnce(found)) {
      store_->update(table_, scores_, scanIndex_, found, millis());
      // SSID や BSSID はログに出さない
      Serial.printf("[SCAN] #%u APs=%u (今回 %u)\n", static_cast<unsigned>(scanIndex_),
                    static_cast<unsigned>(table_.count), static_cast<unsigned>(found));
    }
    vTaskDelay(pdMS_TO_TICKS(params::kScanIntervalMs));
  }
}

}  // namespace airscope
