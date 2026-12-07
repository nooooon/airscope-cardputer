#include "OverviewScreen.h"

#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kSlotWidth = 17;
constexpr int kBarWidth = 13;
constexpr int kChartLeft = (theme::kScreenWidth - kSlotWidth * static_cast<int>(params::kChannelCount)) / 2;
constexpr int kCountLabelHeight = 10;  // 棒の上の AP 数
constexpr int kChLabelY = 113;          // ch 番号の行（上端）
constexpr int kBarBottom = kChLabelY - 3;
constexpr int kFooterY = 128;           // 下段の文字の中心
}  // namespace

void OverviewScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  const ChannelScores& s = data.scores;
  // AP が無ければ推奨は出さない（巡回受信では利用率だけで総合判定の推奨 ch が出るため）
  const uint8_t recommended = s.recommended == 0 ? 0 : data.report.recommended;
  const int barTop = top + kCountLabelHeight + 4;
  const int maxBarHeight = kBarBottom - barTop;

  canvas.drawFastHLine(kChartLeft - 2, kBarBottom + 1, kSlotWidth * params::kChannelCount + 2,
                       theme::kTextDim);

  for (size_t i = 0; i < params::kChannelCount; ++i) {
    const int ch = static_cast<int>(i) + params::kMinChannel;
    const int slotX = kChartLeft + static_cast<int>(i) * kSlotWidth;
    const int barX = slotX + (kSlotWidth - kBarWidth) / 2;
    const int cx = slotX + kSlotWidth / 2;

    // 棒（スコア 0 でも AP がいれば 1px は見せる）
    int h = s.score[i] * maxBarHeight / params::kScoreMax;
    if (h == 0 && s.raw[i] > 0.0f) h = 1;
    if (h > 0) {
      canvas.fillRect(barX, kBarBottom - h + 1, kBarWidth, h, theme::colorForScore(s.score[i]));
    }

    // 推奨 ch を白枠で囲む
    if (ch == recommended) {
      canvas.drawRect(slotX, barTop - 1, kSlotWidth, kBarBottom - barTop + 3, theme::kHighlight);
    }

    canvas.setFont(theme::fontMono());
    canvas.setTextDatum(top_center);
    // 棒の上：その ch の AP 数
    if (s.apCount[i] > 0) {
      canvas.setTextColor(theme::kTextDim);
      canvas.drawNumber(s.apCount[i], cx, top + 2);
    }
    // ch 番号
    canvas.setTextColor(ch == recommended ? theme::kHighlight : theme::kText);
    canvas.drawNumber(ch, cx, kChLabelY);
  }

  // 下段：推奨 ch と AP 数、スキャン回数
  char line[64];
  if (data.scanCount == 0) {
    snprintf(line, sizeof(line), "スキャン中…");
  } else if (recommended == 0) {
    snprintf(line, sizeof(line), "APなし  #%u", static_cast<unsigned>(data.scanCount));
  } else {
    snprintf(line, sizeof(line), "推奨 ch%u   AP %u台   #%u", static_cast<unsigned>(recommended),
             static_cast<unsigned>(data.table.count), static_cast<unsigned>(data.scanCount));
  }
  canvas.setFont(theme::fontJa());
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(theme::kHighlight);
  canvas.drawString(line, theme::kScreenWidth / 2, kFooterY);
}

}  // namespace airscope
