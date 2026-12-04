#pragma once
// 画面 1：ch1〜13 の混雑スコアの棒グラフと推奨 ch。

#include "ui/Screen.h"

namespace airscope {

class OverviewScreen : public Screen {
 public:
  const char* name() const override { return "概要"; }
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;
};

}  // namespace airscope
