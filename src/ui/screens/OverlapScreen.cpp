#include "OverlapScreen.h"

#include <cmath>

#include "core/ap_table.h"
#include "core/overlap.h"
#include "ui/text_util.h"
#include "ui/theme.h"

namespace airscope {

namespace {
// 横軸：ch0〜14 を描画範囲にする（ch1 と ch13 の山の裾が少し見える）
constexpr float kChFrom = 0.0f;
constexpr float kChTo = 14.0f;
constexpr int kPlotLeft = 20;
constexpr int kPlotRight = theme::kScreenWidth - 4;
constexpr int kChLabelY = 125;           // ch 番号の行（上端）
constexpr int kBaseline = kChLabelY - 3;  // RSSI -90 の位置
constexpr int kCurveSteps = 20;          // 山 1 つを描く線分の数
constexpr int kLabeledAps = 5;           // SSID を書く AP の数（強い順）

int chToX(float ch) {
  return kPlotLeft + static_cast<int>((ch - kChFrom) / (kChTo - kChFrom) * (kPlotRight - kPlotLeft));
}

float rssiRatio(int8_t rssi) {
  float r = static_cast<float>(rssi - theme::kRssiPlotBottom) /
            static_cast<float>(theme::kRssiPlotTop - theme::kRssiPlotBottom);
  if (r < 0.0f) r = 0.0f;
  if (r > 1.0f) r = 1.0f;
  return r;
}

}  // namespace

void OverlapScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  const int plotTop = top + 12;  // 一番上の山の SSID を書く余白
  const int plotHeight = kBaseline - plotTop;

  // 目盛り：RSSI（-40〜-90、10dB ごと）
  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(theme::kTextDim);
  for (int dbm = theme::kRssiPlotTop; dbm >= theme::kRssiPlotBottom; dbm -= 10) {
    const int y = kBaseline - static_cast<int>(rssiRatio(static_cast<int8_t>(dbm)) * plotHeight);
    if (dbm != theme::kRssiPlotBottom) {
      for (int x = kPlotLeft; x < kPlotRight; x += 4) canvas.drawPixel(x, y, theme::kStatusBarBg);
    }
    if (dbm % 20 == 0 || dbm == theme::kRssiPlotTop) {
      canvas.drawNumber(dbm, kPlotLeft - 2, y);
    }
  }
  canvas.drawFastHLine(kPlotLeft, kBaseline, kPlotRight - kPlotLeft, theme::kTextDim);

  // 目盛り：ch
  canvas.setTextDatum(top_center);
  for (int ch = params::kMinChannel; ch <= params::kMaxChannel; ++ch) {
    canvas.setTextColor(ch == data.scores.recommended ? theme::kHighlight : theme::kText);
    canvas.drawNumber(ch, chToX(static_cast<float>(ch)), kChLabelY);
  }

  const size_t n = sortIndices(data.table, SortMode::Rssi, order_);
  if (n == 0) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(data.scanCount == 0 ? "スキャン中…" : "APなし", theme::kScreenWidth / 2,
                      plotTop + plotHeight / 2);
    return;
  }

  // 山：弱い AP から描いて、強い AP を上に重ねる
  canvas.setClipRect(kPlotLeft, top, kPlotRight - kPlotLeft, kBaseline - top + 1);
  for (size_t k = n; k-- > 0;) {
    const ApInfo& ap = data.table.aps[order_[k]];
    const ChannelSpan span = apSpan(ap.channel, ap.second);
    const int peak = static_cast<int>(rssiRatio(ap.rssi) * plotHeight);
    const uint16_t color = theme::kApPalette[k % theme::kApPaletteSize];

    int prevX = chToX(span.center - span.halfWidth);
    int prevY = kBaseline;
    for (int step = 1; step <= kCurveSteps; ++step) {
      const float t = -1.0f + 2.0f * static_cast<float>(step) / kCurveSteps;  // -1〜1
      const float ch = span.center + t * span.halfWidth;
      const int x = chToX(ch);
      const int y = kBaseline - static_cast<int>(peak * std::sqrt(std::fmax(0.0f, 1.0f - t * t)));
      canvas.drawLine(prevX, prevY, x, y, color);
      prevX = x;
      prevY = y;
    }
  }

  // 強い AP だけ山頂に SSID を書く
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(bottom_center);
  char label[40];
  for (size_t k = 0; k < n && k < static_cast<size_t>(kLabeledAps); ++k) {
    const ApInfo& ap = data.table.aps[order_[k]];
    const ChannelSpan span = apSpan(ap.channel, ap.second);
    const int peakY = kBaseline - static_cast<int>(rssiRatio(ap.rssi) * plotHeight);
    fitText(canvas, ap.ssid[0] ? ap.ssid : theme::kHiddenSsidLabel, 60, label, sizeof(label));
    canvas.setTextColor(theme::kApPalette[k % theme::kApPaletteSize]);
    canvas.drawString(label, chToX(span.center), peakY - 1);
  }
  canvas.clearClipRect();
}

}  // namespace airscope
