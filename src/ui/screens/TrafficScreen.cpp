#include "TrafficScreen.h"

#include <Arduino.h>

#include "core/display_math.h"
#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kSlotWidth = 17;
constexpr int kBarWidth = 13;
constexpr int kChartLeft = (theme::kScreenWidth - kSlotWidth * static_cast<int>(params::kChannelCount)) / 2;
constexpr int kMarkerTop = 27;    // ▼ の上端
constexpr int kMarkerHeight = 4;
constexpr int kValueY = 33;       // 棒の上の数値（上端）
constexpr int kBarTop = 41;
constexpr int kChLabelY = 109;    // ch 番号の行（上端）
constexpr int kBarBottom = kChLabelY - 3;
constexpr int kFooterY = 127;     // 下段の文字の中心
}  // namespace

void TrafficScreen::onKey(KeyAction action) {
  switch (action) {
    case KeyAction::Up:
    case KeyAction::Down:
      mode_ = mode_ == Mode::Utilization ? Mode::Packets : Mode::Utilization;
      break;
    case KeyAction::Left:
    case KeyAction::Right: {
      if (collector_ == nullptr || !collector_->supportsDwell()) break;
      const int step = action == KeyAction::Right ? 1 : -1;
      const uint32_t next = stepDwellMs(collector_->dwellMs(), step);
      if (next != collector_->dwellMs()) {
        collector_->setDwellMs(next);
        Serial.printf("[UI] 滞在時間を %ums に変更\n", static_cast<unsigned>(next));
      }
      break;
    }
    default:
      break;
  }
}

void TrafficScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  if (data.currentChannel == 0) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("スキャン方式では計測しません", theme::kScreenWidth / 2,
                      (top + theme::kScreenHeight) / 2);
    return;
  }

  // 目盛りの上限
  uint32_t scaleMax = 100;
  if (mode_ == Mode::Packets) {
    float maxPps = 0.0f;
    for (const ChannelMetrics& m : data.metrics) {
      if (m.packetsPerSec > maxPps) maxPps = m.packetsPerSec;
    }
    scaleMax = niceScaleMax(maxPps, theme::kPacketScaleMin);
  }

  // 上段：表示している値と目盛りの上限
  char line[48];
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(middle_left);
  canvas.setTextColor(theme::kText);
  canvas.drawString(mode_ == Mode::Utilization ? "利用率%（観測）" : "パケット数/秒", 3, top + 7);
  snprintf(line, sizeof(line), "上限 %u", static_cast<unsigned>(scaleMax));
  canvas.setTextDatum(middle_right);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString(line, theme::kScreenWidth - 3, top + 7);

  const int maxBarHeight = kBarBottom - kBarTop;
  canvas.drawFastHLine(kChartLeft - 2, kBarBottom + 1, kSlotWidth * params::kChannelCount + 2,
                       theme::kTextDim);

  for (size_t i = 0; i < params::kChannelCount; ++i) {
    const int ch = static_cast<int>(i) + params::kMinChannel;
    const ChannelMetrics& m = data.metrics[i];
    const int slotX = kChartLeft + static_cast<int>(i) * kSlotWidth;
    const int barX = slotX + (kSlotWidth - kBarWidth) / 2;
    const int cx = slotX + kSlotWidth / 2;
    const bool measuring = ch == data.currentChannel;

    if (measuring) {
      canvas.fillTriangle(cx - 3, kMarkerTop, cx + 3, kMarkerTop, cx, kMarkerTop + kMarkerHeight,
                          theme::kHighlight);
    }

    if (m.rounds > 0) {
      const float value = mode_ == Mode::Utilization ? m.utilizationPct : m.packetsPerSec;
      int h = static_cast<int>(value * maxBarHeight / static_cast<float>(scaleMax) + 0.5f);
      if (h > maxBarHeight) h = maxBarHeight;
      if (h == 0 && value > 0.0f) h = 1;
      if (h > 0) {
        canvas.fillRect(barX, kBarBottom - h + 1, kBarWidth, h, theme::colorForUtil(m.utilizationPct));
      }
      char text[8];
      if (mode_ == Mode::Utilization) {
        snprintf(text, sizeof(text), "%d", static_cast<int>(value + 0.5f));
      } else {
        formatCompact(value, text, sizeof(text));
      }
      canvas.setFont(theme::fontTiny());
      canvas.setTextDatum(top_center);
      canvas.setTextColor(theme::kText);
      canvas.drawString(text, cx, kValueY);
    }

    canvas.setFont(theme::fontMono());
    canvas.setTextDatum(top_center);
    canvas.setTextColor(measuring ? theme::kHighlight : theme::kTextDim);
    canvas.drawNumber(ch, cx, kChLabelY);
  }

  drawFooter(canvas, data);
}

void TrafficScreen::drawFooter(M5Canvas& canvas, const Snapshot& data) {
  float totalPps = 0.0f;
  for (const ChannelMetrics& m : data.metrics) totalPps += m.packetsPerSec;
  char total[8];
  formatCompact(totalPps, total, sizeof(total));

  // 要求した滞在時間（反映は次の ch から）
  const unsigned dwell =
      collector_ != nullptr ? static_cast<unsigned>(collector_->dwellMs()) : data.dwellMs;
  char line[64];
  snprintf(line, sizeof(line), "合計 %spkt/s  滞在 %ums  欠落 %u", total, dwell,
           static_cast<unsigned>(data.droppedFrames));
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(theme::kText);
  canvas.drawString(line, theme::kScreenWidth / 2, kFooterY);
}

}  // namespace airscope
