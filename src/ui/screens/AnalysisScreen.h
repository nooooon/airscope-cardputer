#pragma once
// 画面 5：解析。ch1〜13 の利用率（観測）・予約（Duration 推定）・BSS Load・再送率・ノイズの一覧。
// ノイズは目安なので、全 ch の平均との差も出す。値が足りないものは "--"。

#include "ui/Screen.h"

namespace airscope {

class AnalysisScreen : public Screen {
 public:
  const char* name() const override { return "解析"; }
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;
};

}  // namespace airscope
