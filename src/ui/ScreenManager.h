#pragma once
// 画面の切り替え、キー入力の振り分け、ステータスバーと画面の描画を行う。

#include <M5GFX.h>

#include "core/key_map.h"
#include "ui/Screen.h"

namespace airscope {

class ScreenManager {
 public:
  explicit ScreenManager(M5GFX& display);

  // 描画用スプライトを確保する。失敗したら false。
  bool begin();

  // キーボードを読んで操作を処理する（M5Cardputer.update() の後に呼ぶ）
  void handleInput();

  // ステータスバーと現在の画面を描いて画面に転送する
  void drawFrame();

 private:
  void dispatch(const KeyEvent& ev);
  void switchTo(uint8_t index);
  void drawStatusBar();
  void pollBattery();

  M5GFX& display_;
  M5Canvas canvas_;
  uint8_t current_ = 0;
  bool paused_ = false;
  int32_t batteryLevel_ = -1;  // 0〜100、取得できないときは負
  uint32_t lastBatteryPollMs_ = 0;
};

}  // namespace airscope
