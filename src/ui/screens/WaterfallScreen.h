#pragma once
// 画面 7：ウォーターフォール。ch × 時間のヒートマップ（新しい行が上、1 行 = 1 周）。
// ;/. で利用率と判定スコアを切り替える。

#include "ui/Screen.h"

namespace airscope {

class WaterfallScreen : public Screen {
 public:
  const char* name() const override { return "ウォーターフォール"; }
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  bool showScore_ = false;  // false：利用率、true：判定スコア
};

}  // namespace airscope
