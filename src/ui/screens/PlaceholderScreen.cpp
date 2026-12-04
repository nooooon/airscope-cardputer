#include "PlaceholderScreen.h"

#include "ui/theme.h"

namespace airscope {

void PlaceholderScreen::draw(M5Canvas& canvas, int top, const Snapshot&) {
  const int cx = theme::kScreenWidth / 2;
  const int bodyHeight = theme::kScreenHeight - top;

  canvas.setTextDatum(middle_center);

  canvas.setFont(theme::fontJa());
  canvas.setTextColor(theme::kHighlight);
  canvas.drawString(name_, cx, top + bodyHeight / 2 - 14);

  canvas.setFont(theme::fontJaSmall());
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString(phase_, cx, top + bodyHeight / 2 + 6);
  canvas.drawString("1-7:画面切替  Space:一時停止", cx, theme::kScreenHeight - 10);
}

}  // namespace airscope
