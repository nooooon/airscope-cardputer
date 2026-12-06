#include "ApListScreen.h"

#include <cstring>

#include "ui/text_util.h"
#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kRowHeight = 12;
constexpr int kVisibleRows = 9;
// 列の位置
constexpr int kSsidX = 2;
constexpr int kSsidWidth = 94;
constexpr int kChRight = 112;
constexpr int kDbmRight = 136;
constexpr int kBarX = 140;
constexpr int kBarWidth = 30;
constexpr int kSecX = 175;
constexpr int kStdX = 224;  // "ax" が右端のスクロール表示に重ならない位置
}  // namespace

void ApListScreen::onKey(KeyAction action) {
  switch (action) {
    case KeyAction::Up:
      --selected_;
      movedByKey_ = true;
      break;
    case KeyAction::Down:
      ++selected_;
      movedByKey_ = true;
      break;
    case KeyAction::Left:
    case KeyAction::Right:
      sortMode_ = sortMode_ == SortMode::Rssi ? SortMode::Channel : SortMode::Rssi;
      break;
    default:  // Enter（AP 詳細）は P3
      break;
  }
}

void ApListScreen::updateSelection(const Snapshot& data, size_t n) {
  if (n == 0) {
    selected_ = 0;
    scrollTop_ = 0;
    hasSelectedBssid_ = false;
    return;
  }
  if (!movedByKey_ && hasSelectedBssid_) {
    // 並び順が変わっても、前に選んでいた AP を探して選び直す
    for (size_t i = 0; i < n; ++i) {
      if (std::memcmp(data.table.aps[order_[i]].bssid, selectedBssid_, sizeof(selectedBssid_)) == 0) {
        selected_ = static_cast<int>(i);
        break;
      }
    }
  }
  movedByKey_ = false;
  if (selected_ < 0) selected_ = 0;
  if (selected_ >= static_cast<int>(n)) selected_ = static_cast<int>(n) - 1;
  std::memcpy(selectedBssid_, data.table.aps[order_[selected_]].bssid, sizeof(selectedBssid_));
  hasSelectedBssid_ = true;

  if (selected_ < scrollTop_) scrollTop_ = selected_;
  if (selected_ >= scrollTop_ + kVisibleRows) scrollTop_ = selected_ - kVisibleRows + 1;
  if (scrollTop_ < 0) scrollTop_ = 0;
}

void ApListScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  const size_t n = sortIndices(data.table, sortMode_, order_);
  updateSelection(data, n);

  // 見出し
  const int headerY = top + 1;
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextColor(theme::kTextDim);
  canvas.setTextDatum(top_left);
  char header[32];
  snprintf(header, sizeof(header), "SSID %s %u件", sortMode_ == SortMode::Rssi ? "強い順" : "ch順",
           static_cast<unsigned>(n));
  canvas.drawString(header, kSsidX, headerY);
  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(top_right);
  canvas.drawString("ch", kChRight, headerY + 2);
  canvas.drawString("dBm", kDbmRight, headerY + 2);
  canvas.setTextDatum(top_left);
  canvas.drawString("sec", kSecX, headerY + 2);

  const int listTop = top + kRowHeight + 1;
  if (n == 0) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.drawString(data.scanCount == 0 ? "スキャン中…" : "APなし", theme::kScreenWidth / 2,
                      listTop + kRowHeight * kVisibleRows / 2);
    return;
  }

  char ssid[40];
  for (int row = 0; row < kVisibleRows; ++row) {
    const int pos = scrollTop_ + row;
    if (pos >= static_cast<int>(n)) break;
    const ApInfo& ap = data.table.aps[order_[pos]];
    const int y = listTop + row * kRowHeight;
    const bool sel = pos == selected_;
    const uint16_t fg = sel ? theme::kBackground : theme::kText;
    if (sel) {
      canvas.fillRect(0, y, theme::kScreenWidth, kRowHeight, theme::kText);
    }

    // SSID（日本語あり）
    canvas.setFont(theme::fontJaSmall());
    canvas.setTextDatum(middle_left);
    canvas.setTextColor(ap.ssid[0] ? fg : (sel ? theme::kStatusBarBg : theme::kTextDim));
    fitText(canvas, ap.ssid[0] ? ap.ssid : theme::kHiddenSsidLabel, kSsidWidth, ssid, sizeof(ssid));
    canvas.drawString(ssid, kSsidX, y + kRowHeight / 2);

    // 数値は等幅
    canvas.setFont(theme::fontMono());
    canvas.setTextColor(fg);
    canvas.setTextDatum(middle_right);
    canvas.drawNumber(ap.channel, kChRight, y + kRowHeight / 2);
    canvas.drawNumber(ap.rssi, kDbmRight, y + kRowHeight / 2);

    // RSSI バー
    int w = (ap.rssi - theme::kRssiPlotBottom) * kBarWidth / (theme::kRssiPlotTop - theme::kRssiPlotBottom);
    if (w < 1) w = 1;
    if (w > kBarWidth) w = kBarWidth;
    canvas.drawRect(kBarX, y + 3, kBarWidth, kRowHeight - 6, theme::kStatusBarBg);
    canvas.fillRect(kBarX, y + 3, w, kRowHeight - 6, sel ? theme::kBackground : theme::kText);

    canvas.setTextDatum(middle_left);
    canvas.drawString(securityLabel(ap.security), kSecX, y + kRowHeight / 2);
    canvas.drawString(standardLabel(ap), kStdX, y + kRowHeight / 2);
  }

  // スクロールの位置（右端の細い線）
  if (static_cast<int>(n) > kVisibleRows) {
    const int trackH = kRowHeight * kVisibleRows;
    const int thumbH = trackH * kVisibleRows / static_cast<int>(n);
    const int thumbY = listTop + trackH * scrollTop_ / static_cast<int>(n);
    canvas.fillRect(theme::kScreenWidth - 2, thumbY, 2, thumbH < 4 ? 4 : thumbH, theme::kTextDim);
  }
}

}  // namespace airscope
