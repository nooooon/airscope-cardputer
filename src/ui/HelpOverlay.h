#pragma once
// 操作ヘルプ（h キー）。今の画面を切り替えずに、その上に重ねて描く。

#include <M5GFX.h>

#include <cstdint>

#include "core/key_map.h"

namespace airscope {

class HelpOverlay {
 public:
  void open(uint8_t screenIndex) {
    open_ = true;
    screen_ = screenIndex;
    scroll_ = 0;
  }
  void close() { open_ = false; }
  bool isOpen() const { return open_; }

  // ; . でスクロールする（それ以外のキーは使わない）
  void onKey(KeyAction action);

  // top（ステータスバーの下端）より下を塗りつぶして描く
  void draw(M5Canvas& canvas, int top, const char* screenName);

 private:
  bool open_ = false;
  uint8_t screen_ = 0;
  int scroll_ = 0;
};

}  // namespace airscope
