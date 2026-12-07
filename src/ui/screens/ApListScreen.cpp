#include "ApListScreen.h"

#include <cstring>

#include "core/ap_traffic.h"
#include "core/display_math.h"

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
// 詳細
constexpr int kDetailRowHeight = 13;
constexpr int kDetailLabelX = 3;
constexpr int kDetailValueX = 52;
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
      if (!detail_) sortMode_ = sortMode_ == SortMode::Rssi ? SortMode::Channel : SortMode::Rssi;
      break;
    case KeyAction::Enter:
      if (hasSelectedBssid_) detail_ = true;
      break;
    case KeyAction::Back:
      detail_ = false;
      break;
    default:
      break;
  }
}

bool ApListScreen::finderTarget(FinderTarget& out) const {
  if (!selectedVisible_) return false;
  out = selectedTarget_;
  return true;
}

void ApListScreen::rememberSelected(const ApInfo& ap) {
  std::memcpy(selectedTarget_.bssid, ap.bssid, sizeof(selectedTarget_.bssid));
  selectedTarget_.channel = ap.channel;
  std::memcpy(selectedTarget_.ssid, ap.ssid, sizeof(selectedTarget_.ssid) - 1);
  selectedTarget_.ssid[sizeof(selectedTarget_.ssid) - 1] = '\0';
  selectedVisible_ = true;
}

void ApListScreen::updateSelection(const Snapshot& data, size_t n) {
  if (n == 0) {
    selected_ = 0;
    scrollTop_ = 0;
    hasSelectedBssid_ = false;
    selectedVisible_ = false;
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
  rememberSelected(data.table.aps[order_[selected_]]);

  if (selected_ < scrollTop_) scrollTop_ = selected_;
  if (selected_ >= scrollTop_ + kVisibleRows) scrollTop_ = selected_ - kVisibleRows + 1;
  if (scrollTop_ < 0) scrollTop_ = 0;
}

int ApListScreen::findSelected(const Snapshot& data, size_t n) const {
  if (!hasSelectedBssid_) return -1;
  for (size_t i = 0; i < n; ++i) {
    if (std::memcmp(data.table.aps[order_[i]].bssid, selectedBssid_, sizeof(selectedBssid_)) == 0) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void ApListScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  const size_t n = sortIndices(data.table, sortMode_, order_);
  if (detail_) {
    drawDetail(canvas, top, data, n);
  } else {
    updateSelection(data, n);
    drawList(canvas, top, data, n);
  }
}

void ApListScreen::drawDetail(M5Canvas& canvas, int top, const Snapshot& data, size_t n) {
  // ;/. で動かしたときは一覧と同じように選び直す。そうでなければ同じ AP を探す
  int found = -1;
  if (n == 0) {
    movedByKey_ = false;  // AP が 1 台も無い：消えた AP の情報を出さない
  } else if (movedByKey_) {
    updateSelection(data, n);
    found = selected_;
  } else {
    found = findSelected(data, n);
  }
  if (found < 0) {
    selectedVisible_ = false;
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("このAPは見えなくなりました", theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 - 8);
    canvas.setFont(theme::fontJaSmall());
    canvas.drawString("` で一覧に戻る", theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 + 10);
    return;
  }
  selected_ = found;
  const ApInfo& ap = data.table.aps[order_[selected_]];
  rememberSelected(ap);
  char text[64];
  char fitted[64];

  // SSID
  canvas.setFont(theme::fontJa());
  canvas.setTextDatum(top_left);
  canvas.setTextColor(ap.ssid[0] ? theme::kHighlight : theme::kTextDim);
  fitText(canvas, ap.ssid[0] ? ap.ssid : theme::kHiddenSsidLabel, theme::kScreenWidth - 40, fitted,
          sizeof(fitted));
  canvas.drawString(fitted, kDetailLabelX, top + 2);
  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(top_right);
  canvas.setTextColor(theme::kTextDim);
  snprintf(text, sizeof(text), "%d/%u", selected_ + 1, static_cast<unsigned>(n));
  canvas.drawString(text, theme::kScreenWidth - 3, top + 4);

  int y = top + 18;
  auto row = [&](const char* label, const char* value, uint16_t color) {
    canvas.setFont(theme::fontJaSmall());
    canvas.setTextDatum(top_left);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(label, kDetailLabelX, y);
    canvas.setTextColor(color);
    fitText(canvas, value, theme::kScreenWidth - kDetailValueX - 3, fitted, sizeof(fitted));
    canvas.drawString(fitted, kDetailValueX, y);
    y += kDetailRowHeight;
  };

  // BSSID（AP 一覧の中だけで表示する）
  const uint8_t* b = ap.bssid;
  snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
  row("BSSID", text, theme::kText);

  if (ap.second == SecondChannel::None) {
    snprintf(text, sizeof(text), "%u  幅 20MHz", static_cast<unsigned>(ap.channel));
  } else {
    snprintf(text, sizeof(text), "%u  幅 40MHz（2次 ch%d）", static_cast<unsigned>(ap.channel),
             secondaryChannel(ap.channel, ap.second));
  }
  row("ch", text, theme::kText);

  text[0] = '\0';
  const char* sep = "";
  const struct {
    bool on;
    const char* name;
  } phys[] = {{ap.phyB, "b"}, {ap.phyG, "g"}, {ap.phyN, "n"}, {ap.phyAx, "ax"}};
  for (const auto& p : phys) {
    if (!p.on) continue;
    snprintf(text + std::strlen(text), sizeof(text) - std::strlen(text), "%s%s", sep, p.name);
    sep = "/";
  }
  if (text[0] == '\0') snprintf(text, sizeof(text), "-");
  snprintf(text + std::strlen(text), sizeof(text) - std::strlen(text), "   暗号 %s", securityLabel(ap.security));
  row("規格", text, theme::kText);

  snprintf(text, sizeof(text), "%d dBm", static_cast<int>(ap.rssi));
  row("RSSI", text, theme::kText);

  if (ap.hasBssLoad) {
    const int pct = static_cast<int>(ap.bssLoadUtil * 100 / 255);
    snprintf(text, sizeof(text), "端末 %u台  利用率 %d%%", static_cast<unsigned>(ap.bssLoadStations), pct);
    row("BSS Load", text, theme::colorForUtil(static_cast<float>(pct)));
  } else {
    row("BSS Load", "なし", theme::kTextDim);
  }

  const ApTraffic& t = ap.traffic;
  if (!data.sniffer) {
    row("観測", "スキャン方式では計測しません", theme::kTextDim);
  } else if (!t.measured) {
    row("観測", "まだこの ch を計測していません", theme::kTextDim);
  } else {
    char bytes[8];
    char frames[8];
    formatCompact(t.bytesPerSec, bytes, sizeof(bytes));
    formatCompact(t.framesPerSec, frames, sizeof(frames));
    snprintf(text, sizeof(text), "端末 %u台  %sB/s  %spkt/s", static_cast<unsigned>(t.stations), bytes,
             frames);
    row("観測", text, theme::kText);
    float retry = 0.0f;
    if (apRetryPct(t, retry)) {
      snprintf(text, sizeof(text), "%d%%", static_cast<int>(retry + 0.5f));
      row("再送", text, theme::colorForRetry(retry));
    } else {
      row("再送", "--（データが少ない）", theme::kTextDim);
    }
  }

  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(bottom_left);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString("` 戻る  ;. 前後のAP", kDetailLabelX, theme::kScreenHeight - 1);
}

void ApListScreen::drawList(M5Canvas& canvas, int top, const Snapshot& data, size_t n) {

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
