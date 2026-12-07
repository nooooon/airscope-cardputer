#pragma once
// AP 探索（f）：AP 一覧で選んだ AP の RSSI を大きく出し、近づくほど高く・速い音を鳴らす。
// , / で音量（0 は消音）、` で戻る（巡回を再開する）。

#include "collect/ICollector.h"
#include "ui/FinderTarget.h"
#include "ui/Screen.h"

namespace airscope {

class FinderScreen : public Screen {
 public:
  const char* name() const override { return "AP探索"; }
  void setCollector(ICollector* collector) { collector_ = collector; }
  void setTarget(const FinderTarget& target) { target_ = target; }
  void onEnter() override;
  void onLeave() override;
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  void applyVolume();
  void playTone(const Snapshot& data);

  ICollector* collector_ = nullptr;
  FinderTarget target_;
  uint8_t volume_ = params::kFinderDefaultVolume;
  uint32_t lastToneMs_ = 0;
};

}  // namespace airscope
