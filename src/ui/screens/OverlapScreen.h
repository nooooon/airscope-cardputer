#pragma once
// 画面 2：AP を山型で描き、チャンネルの重なりを見せる。

#include "core/params.h"
#include "ui/Screen.h"

namespace airscope {

class OverlapScreen : public Screen {
 public:
  const char* name() const override { return "重なり"; }
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  uint8_t order_[params::kMaxAps];
};

}  // namespace airscope
