#pragma once
// 画面の切り替え、キー入力の振り分け、ステータスバーと画面の描画を行う。

#include <M5GFX.h>

#include "ble/BleScanner.h"
#include "collect/ICollector.h"
#include "core/key_map.h"
#include "data/DataStore.h"
#include "ui/HelpOverlay.h"
#include "ui/Screen.h"

namespace airscope {

class ScreenManager {
 public:
  ScreenManager(M5GFX& display, DataStore& store, ICollector& collector, BleScanner& ble);

  // 描画用スプライトを確保する。失敗したら false。
  bool begin();

  // キーボードを読んで操作を処理する（M5Cardputer.update() の後に呼ぶ）
  void handleInput();

  // スナップショットを取り、ステータスバーと現在の画面を描いて画面に転送する
  void drawFrame();

 private:
  void dispatch(const KeyEvent& ev);
  void dispatchHelp(const KeyEvent& ev);
  void switchTo(uint8_t index);
  void drawStatusBar();
  void pollBattery();

  M5GFX& display_;
  DataStore& store_;
  ICollector& collector_;
  BleScanner& ble_;
  M5Canvas canvas_;
  Snapshot snapshot_;  // UI が読むのはこのコピーだけ
  uint8_t current_ = 0;
  uint8_t previous_ = 0;  // 数字キー以外の画面（AP 探索・BLE）から ` で戻る先
  HelpOverlay help_;   // h キーの操作ヘルプ（今の画面の上に重ねる）
  KeyDebouncer keys_;  // 押された瞬間の検出（チャタリングを除く）
  int32_t batteryLevel_ = -1;  // 0〜100、取得できないときは負
  uint32_t lastBatteryPollMs_ = 0;
  uint32_t hintStartMs_ = 0;  // 「h:ヘルプ」の案内を出し始めた時刻（画面を使えるようになった時）
};

}  // namespace airscope
