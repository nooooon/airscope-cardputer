#include "WaterfallScreen.h"

#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kSlotWidth = 17;  // 概要画面と同じ列幅
constexpr int kCellWidth = 15;
constexpr int kChartLeft = (theme::kScreenWidth - kSlotWidth * static_cast<int>(params::kChannelCount)) / 2;
constexpr int kGridTop = 25;    // 最新の行
constexpr int kRowHeight = 1;
constexpr int kChLabelY = kGridTop + static_cast<int>(params::kWaterfallRows) * kRowHeight + 1;
}  // namespace

void WaterfallScreen::onKey(KeyAction action) {
  if (action == KeyAction::Up || action == KeyAction::Down) showScore_ = !showScore_;
}

void WaterfallScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  // 上段：表示している値と 1 行の時間
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(theme::kText);
  canvas.drawString(showScore_ ? "判定スコア" : (data.sniffer ? "利用率%" : "利用率（スキャン方式は無し）"), 3,
                    top + 6);
  char line[40];
  if (data.sniffer) {
    const unsigned roundMs = static_cast<unsigned>(data.dwellMs) * params::kChannelCount;
    snprintf(line, sizeof(line), "1行=1周 約%u.%u秒", roundMs / 1000, (roundMs % 1000) / 100);
  } else {
    snprintf(line, sizeof(line), "1行=1スキャン");
  }
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString(line, theme::kScreenWidth - 3, top + 6);

  const WaterfallHistory& h = data.waterfall;
  if (h.count == 0) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.drawString("記録中…", theme::kScreenWidth / 2, kGridTop + 40);
  }
  for (size_t age = 0; age < h.count; ++age) {
    const uint8_t* row = showScore_ ? h.scoreAt(age) : h.utilAt(age);
    const int y = kGridTop + static_cast<int>(age) * kRowHeight;
    for (size_t i = 0; i < params::kChannelCount; ++i) {
      const int x = kChartLeft + static_cast<int>(i) * kSlotWidth + (kSlotWidth - kCellWidth) / 2;
      canvas.fillRect(x, y, kCellWidth, kRowHeight, theme::heatColor(row[i]));
    }
  }

  // ch 番号（推奨 ch を白で）
  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(top_center);
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    const int ch = static_cast<int>(i) + params::kMinChannel;
    canvas.setTextColor(ch == data.report.recommended ? theme::kHighlight : theme::kTextDim);
    canvas.drawNumber(ch, kChartLeft + static_cast<int>(i) * kSlotWidth + kSlotWidth / 2, kChLabelY);
  }
}

}  // namespace airscope
