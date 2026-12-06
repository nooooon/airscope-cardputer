#include "WifiInit.h"

#include <Arduino.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>

#include "core/params.h"

namespace airscope {

namespace {
bool okOrAlready(esp_err_t err) { return err == ESP_OK || err == ESP_ERR_INVALID_STATE; }

bool check(esp_err_t err, const char* tag, const char* what) {
  if (err != ESP_OK) {
    Serial.printf("[%s] %sに失敗: %d\n", tag, what, err);
    return false;
  }
  return true;
}
}  // namespace

bool initWifiStation(const char* tag) {
  if (!okOrAlready(esp_netif_init()) || !okOrAlready(esp_event_loop_create_default())) {
    Serial.printf("[%s] ネットワーク初期化に失敗\n", tag);
    return false;
  }
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  if (!check(esp_wifi_init(&cfg), tag, "esp_wifi_init")) return false;
  if (!check(esp_wifi_set_storage(WIFI_STORAGE_RAM), tag, "保存先の設定")) return false;
  if (!check(esp_wifi_set_mode(WIFI_MODE_STA), tag, "STA モードの設定")) return false;

  wifi_country_t country = {};
  country.cc[0] = 'J';
  country.cc[1] = 'P';
  country.cc[2] = ' ';
  country.schan = params::kMinChannel;
  country.nchan = params::kChannelCount;
  country.policy = WIFI_COUNTRY_POLICY_MANUAL;
  if (!check(esp_wifi_set_country(&country), tag, "国設定")) return false;
  return check(esp_wifi_start(), tag, "esp_wifi_start");
}

}  // namespace airscope
