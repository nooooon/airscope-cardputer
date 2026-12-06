#include "AnalysisScreen.h"

#include <cmath>

#include "ui/theme.h"

namespace airscope {

namespace {
// 各列の右端の x
constexpr int kColCh = 14;
constexpr int kColUtil = 48;
constexpr int kColReserved = 80;
constexpr int kColBssLoad = 112;
constexpr int kColRetry = 144;
constexpr int kColNoise = 186;
constexpr int kColDiff = 216;
constexpr int kHeaderHeight = 11;
constexpr int kRowHeight = 8;

void drawCell(M5Canvas& canvas, int right, int y, const char* text, uint16_t color) {
  canvas.setTextColor(color);
  canvas.drawString(text, right, y);
}

void drawPct(M5Canvas& canvas, int right, int y, bool valid, float pct, uint16_t color) {
  char text[8];
  if (valid) {
    snprintf(text, sizeof(text), "%d", static_cast<int>(pct + 0.5f));
    drawCell(canvas, right, y, text, color);
  } else {
    drawCell(canvas, right, y, "--", theme::kTextDim);
  }
}
}  // namespace

void AnalysisScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  if (data.currentChannel == 0) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("スキャン方式では計測しません", theme::kScreenWidth / 2,
                      (top + theme::kScreenHeight) / 2);
    return;
  }

  // 見出し
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(top_right);
  canvas.setTextColor(theme::kTextDim);
  const int hy = top + 1;
  canvas.drawString("ch", kColCh, hy);
  canvas.drawString("利用%", kColUtil, hy);
  canvas.drawString("予約%", kColReserved, hy);
  canvas.drawString("BSS%", kColBssLoad, hy);
  canvas.drawString("再送%", kColRetry, hy);
  canvas.drawString("ノイズ", kColNoise, hy);
  canvas.drawString("差", kColDiff, hy);

  float mean = 0.0f;
  const bool hasMean = meanNoiseDbm(data.metrics, params::kChannelCount, mean);

  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(top_right);
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    const int ch = static_cast<int>(i) + params::kMinChannel;
    const ChannelMetrics& m = data.metrics[i];
    const int y = top + kHeaderHeight + static_cast<int>(i) * kRowHeight;
    const bool measured = m.rounds > 0;

    // 計測中の ch の行は背景を少し明るくする
    if (ch == data.currentChannel) {
      canvas.fillRect(0, y - 1, theme::kScreenWidth, kRowHeight, theme::kStatusBarBg);
    }

    char text[8];
    snprintf(text, sizeof(text), "%d", ch);
    drawCell(canvas, kColCh, y, text, theme::kText);

    drawPct(canvas, kColUtil, y, measured, m.utilizationPct, theme::colorForUtil(m.utilizationPct));
    drawPct(canvas, kColReserved, y, measured, m.reservedPct, theme::colorForUtil(m.reservedPct));
    drawPct(canvas, kColBssLoad, y, m.bssLoadPct >= 0, static_cast<float>(m.bssLoadPct),
            theme::colorForUtil(static_cast<float>(m.bssLoadPct)));
    drawPct(canvas, kColRetry, y, measured && m.hasRetry, m.retryPct, theme::colorForRetry(m.retryPct));

    if (measured && m.hasNoise) {
      snprintf(text, sizeof(text), "%d", static_cast<int>(std::lround(m.noiseDbm)));
      drawCell(canvas, kColNoise, y, text, theme::kText);
      if (hasMean) {
        const float diff = m.noiseDbm - mean;
        snprintf(text, sizeof(text), "%+d", static_cast<int>(std::lround(diff)));
        drawCell(canvas, kColDiff, y, text, diff >= theme::kNoiseHighDiffDb ? theme::kBusy : theme::kTextDim);
      }
    } else {
      drawCell(canvas, kColNoise, y, "--", theme::kTextDim);
      drawCell(canvas, kColDiff, y, "--", theme::kTextDim);
    }
  }
}

}  // namespace airscope
