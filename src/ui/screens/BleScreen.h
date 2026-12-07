#pragma once
// BLE 画面（b）：周りの BLE 機器の数・広告の頻度・RSSI の分布・種類別の内訳。
// 開いている間は Wi-Fi の受信を止めて BLE の受動スキャンをする。` か数字キーで戻ると Wi-Fi を再開する。

#include "ble/BleScanner.h"
#include "collect/ICollector.h"
#include "ui/Screen.h"

namespace airscope {

class BleScreen : public Screen {
 public:
  const char* name() const override { return "BLE"; }
  void setSources(ICollector* collector, BleScanner* scanner) {
    collector_ = collector;
    scanner_ = scanner;
  }
  void onEnter() override;
  void onLeave() override;
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

  // Space：一時停止／再開。始められなかったときは、一時停止ではなくやり直す
  void togglePause();

  // ステータスバーの状態表示
  const char* stateLabel() const;

 private:
  void startWhenRadioFree();
  void drawRssi(M5Canvas& canvas, int x, int y, int w, const BleSummary& s);
  void drawKinds(M5Canvas& canvas, int x, int y, int w, const BleSummary& s);

  ICollector* collector_ = nullptr;
  BleScanner* scanner_ = nullptr;
  BleSnapshot snap_;
  bool active_ = false;         // この画面を開いている
  bool radioReleased_ = false;  // Wi-Fi が止まり、BLE を始めた
  int scroll_ = 0;              // 種類の一覧の先頭
};

}  // namespace airscope
