#pragma once
// 画面 6：総合レポート。推奨 ch とその理由、避ける ch と理由、警告の一覧。;/. でスクロール。

#include "ui/Screen.h"

namespace airscope {

class ReportScreen : public Screen {
 public:
  const char* name() const override { return "レポート"; }
  void onEnter() override { scroll_ = 0; }
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  static constexpr int kMaxLines = 24;
  static constexpr size_t kLineBytes = 96;
  struct Line {
    char text[kLineBytes];
    uint16_t color;
    bool large;
  };

  void build(const Snapshot& data);
  Line* add(uint16_t color, bool large);

  Line lines_[kMaxLines];
  int lineCount_ = 0;
  int scroll_ = 0;
};

}  // namespace airscope
