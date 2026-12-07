#pragma once
// 画面の基底クラス。ScreenManager が切り替えと描画の呼び出しを行う。

#include <M5GFX.h>

#include "core/key_map.h"
#include "data/DataStore.h"

namespace airscope {

class Screen {
 public:
  virtual ~Screen() = default;

  // ステータスバーに出す画面名
  virtual const char* name() const = 0;

  // 画面に切り替わったときに呼ばれる
  virtual void onEnter() {}

  // 別の画面に切り替わる直前に呼ばれる（後始末）
  virtual void onLeave() {}

  // 画面切り替え・一時停止以外のキー操作
  virtual void onKey(KeyAction action) { (void)action; }

  // top（ステータスバーの下端）より下に描く。データはスナップショットだけを読む。
  virtual void draw(M5Canvas& canvas, int top, const Snapshot& data) = 0;
};

}  // namespace airscope
