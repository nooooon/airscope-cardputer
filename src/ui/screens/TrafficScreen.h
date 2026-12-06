#pragma once
// 画面 4：トラフィック。ch 別の棒グラフ（パケット数/秒 または 利用率%）。
// ;/. で表示する値を切り替え、,// で 1ch の滞在時間を変える。▼ は計測中の ch。

#include "collect/ICollector.h"
#include "ui/Screen.h"

namespace airscope {

class TrafficScreen : public Screen {
 public:
  const char* name() const override { return "トラフィック"; }
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

  // 滞在時間の変更先（ScreenManager が設定する）
  void setCollector(ICollector* collector) { collector_ = collector; }

 private:
  enum class Mode : uint8_t { Utilization, Packets };

  void drawFooter(M5Canvas& canvas, const Snapshot& data);

  ICollector* collector_ = nullptr;
  Mode mode_ = Mode::Utilization;
};

}  // namespace airscope
