#pragma once
// 収集層の共通インターフェース。
// P1：ScanCollector（パッシブスキャン）、P2：SnifferCollector（巡回受信）、
// 将来：外付け ESP32-C5/C6 から UART で結果を受け取る実装に差し替える。

#include <cstdint>

namespace airscope {

class DataStore;

class ICollector {
 public:
  virtual ~ICollector() = default;

  // 初期化して収集タスクを起動する。失敗したら false。
  virtual bool begin(DataStore& store) = 0;

  // 初期化に成功して収集が動いているか（失敗したら UI に ERR を出す）
  virtual bool isReady() const = 0;

  // 計測の一時停止／再開
  virtual void setPaused(bool paused) = 0;
  virtual bool isPaused() const = 0;

  // ステータスバーに出す収集方式（"SCAN" / "RX"）
  virtual const char* modeLabel() const = 0;

  // ch の滞在時間（巡回受信のときだけ）。次の ch から反映する
  virtual bool supportsDwell() const { return false; }
  virtual void setDwellMs(uint32_t ms) { (void)ms; }
  virtual uint32_t dwellMs() const { return 0; }

  // AP 探索（P4）：巡回をやめて channel に留まり、bssid のビーコンの RSSI を DataStore に書く
  virtual bool supportsFinder() const { return false; }
  virtual void startFinder(const uint8_t* bssid, uint8_t channel) {
    (void)bssid;
    (void)channel;
  }
  virtual void stopFinder() {}

  // BLE 画面（P4）の間、Wi-Fi の受信を止めて電波を譲る。止まるまで待ち、止まれば true
  virtual bool suspendRadio() { return true; }
  // 止めた Wi-Fi の受信を再開する（待たない）
  virtual void resumeRadio() {}
  // Wi-Fi が止まっているか（suspendRadio が時間切れになった後も、止まったら true になる）
  virtual bool radioSuspended() const { return true; }
};

}  // namespace airscope
