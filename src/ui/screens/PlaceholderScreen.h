#pragma once
// 中身が未実装の画面。画面名と実装予定のフェーズだけを表示する。
// 各画面は実装するフェーズで専用クラスに置き換える。

#include "ui/Screen.h"

namespace airscope {

class PlaceholderScreen : public Screen {
 public:
  PlaceholderScreen(const char* name, const char* phase) : name_(name), phase_(phase) {}

  const char* name() const override { return name_; }
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  const char* name_;
  const char* phase_;
};

}  // namespace airscope
