#include "BleScreen.h"

#include <M5Cardputer.h>

#include <cmath>

#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kMarginX = 4;
constexpr int kRowHeight = 13;
constexpr int kKindRows = 6;

const char* kindLabel(BleKind kind) {
  switch (kind) {
    case BleKind::AppleDevice: return "Apple端末";
    case BleKind::Tracker: return "探す・タグ";
    case BleKind::Beacon: return "ビーコン";
    case BleKind::Microsoft: return "Microsoft";
    case BleKind::Google: return "Google";
    case BleKind::Samsung: return "Samsung";
    case BleKind::OtherMaker: return "他メーカー";
    default: return "不明";
  }
}

// RSSI の区分の見出し（params::kBleRssiEdges に合わせる）
constexpr const char* kRssiLabels[params::kBleRssiBucketCount] = {"-50以上", "-60以上", "-70以上",
                                                                   "-80以上", "-90以上", "-90未満"};
}  // namespace

void BleScreen::onEnter() {
  scroll_ = 0;
  started_ = false;
  radioReleased_ = collector_ != nullptr && collector_->suspendRadio();
  if (!radioReleased_) {
    Serial.println("[UI] Wi-Fi を止められないので BLE を始めない");
    return;
  }
  started_ = scanner_ != nullptr && scanner_->start();
}

void BleScreen::onLeave() {
  if (scanner_ != nullptr) scanner_->stop();
  if (collector_ != nullptr) collector_->resumeRadio();
  started_ = false;
  radioReleased_ = false;
}

void BleScreen::onKey(KeyAction action) {
  if (action == KeyAction::Up && scroll_ > 0) --scroll_;
  if (action == KeyAction::Down) ++scroll_;  // 上限は draw で合わせる
}

const char* BleScreen::stateLabel() const {
  if (!radioReleased_ || !started_ || snap_.failed) return "ERR";
  if (scanner_->isPaused()) return "PAUSE";
  return "BLE";
}

void BleScreen::drawRssi(M5Canvas& canvas, int x, int y, int w, const BleSummary& s) {
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(top_left);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString("強さ(dBm)", x, y);
  uint16_t maxCount = 1;
  for (uint16_t c : s.rssiBuckets) maxCount = c > maxCount ? c : maxCount;
  constexpr int kLabelW = 40;
  constexpr int kCountW = 18;
  const int barMax = w - kLabelW - kCountW;
  for (size_t i = 0; i < params::kBleRssiBucketCount; ++i) {
    const int ry = y + kRowHeight * static_cast<int>(i + 1);
    canvas.setTextDatum(top_left);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(kRssiLabels[i], x, ry);
    const uint16_t c = s.rssiBuckets[i];
    const int bw = c * barMax / maxCount;
    // 強いほど緑、弱いほど赤（近くの機器ほど影響が大きい、の目安ではなく強さの段階だけ）
    const uint16_t color = i < 2 ? theme::kFree : (i < 4 ? theme::kBusy : theme::kCongested);
    if (bw > 0) canvas.fillRect(x + kLabelW, ry + 2, bw, kRowHeight - 5, color);
    canvas.setFont(theme::fontMono());
    canvas.setTextDatum(top_right);
    canvas.setTextColor(theme::kText);
    canvas.drawNumber(c, x + w, ry + 2);
    canvas.setFont(theme::fontJaSmall());
  }
}

void BleScreen::drawKinds(M5Canvas& canvas, int x, int y, int w, const BleSummary& s) {
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(top_left);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString("種類", x, y);

  // 多い順に並べる（0 台は出さない）
  uint8_t order[kBleKindCount];
  size_t n = 0;
  for (size_t k = 0; k < kBleKindCount; ++k) {
    if (s.kinds[k] > 0) order[n++] = static_cast<uint8_t>(k);
  }
  for (size_t i = 1; i < n; ++i) {
    for (size_t j = i; j > 0 && s.kinds[order[j]] > s.kinds[order[j - 1]]; --j) {
      const uint8_t t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  }
  if (n == 0) {
    canvas.drawString("まだありません", x, y + kRowHeight);
    return;
  }
  const int maxScroll = n > static_cast<size_t>(kKindRows) ? static_cast<int>(n) - kKindRows : 0;
  if (scroll_ > maxScroll) scroll_ = maxScroll;
  for (int row = 0; row < kKindRows; ++row) {
    const size_t i = static_cast<size_t>(scroll_ + row);
    if (i >= n) break;
    const int ry = y + kRowHeight * (row + 1);
    canvas.setFont(theme::fontJaSmall());
    canvas.setTextDatum(top_left);
    canvas.setTextColor(theme::kText);
    canvas.drawString(kindLabel(static_cast<BleKind>(order[i])), x, ry);
    canvas.setFont(theme::fontMono());
    canvas.setTextDatum(top_right);
    canvas.setTextColor(theme::kHighlight);
    canvas.drawNumber(s.kinds[order[i]], x + w, ry + 2);
  }
  if (scroll_ < maxScroll) {
    canvas.fillTriangle(x + w - 4, y + kRowHeight * (kKindRows + 1) + 1, x + w, y + kRowHeight * (kKindRows + 1) + 1,
                        x + w - 2, y + kRowHeight * (kKindRows + 1) + 4, theme::kTextDim);
  }
}

void BleScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  (void)data;  // BLE の値は BleScanner のスナップショットから読む
  if (scanner_ != nullptr) scanner_->snapshot(snap_);
  if (!radioReleased_ || !started_ || snap_.failed) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kCongested);
    canvas.drawString(radioReleased_ ? "BLE を始められませんでした" : "Wi-Fi を止められませんでした",
                      theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 - 8);
    canvas.setFont(theme::fontJaSmall());
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("` で戻る", theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 + 10);
    return;
  }
  const BleSummary& s = snap_.summary;

  // 上段：機器数と広告の頻度
  char text[64];
  canvas.setFont(theme::fontJa());
  canvas.setTextDatum(top_left);
  canvas.setTextColor(theme::kHighlight);
  if (s.hasRate) {
    snprintf(text, sizeof(text), "機器 %u台   広告 %d/s", static_cast<unsigned>(s.devices),
             static_cast<int>(std::lround(s.advPerSec)));
  } else {
    snprintf(text, sizeof(text), "機器 %u台   広告 --/s", static_cast<unsigned>(s.devices));
  }
  canvas.drawString(text, kMarginX, top + 2);

  // 中段：RSSI の分布（左）と種類別の内訳（右）
  const int panelY = top + 17;
  drawRssi(canvas, kMarginX, panelY, 112, s);
  drawKinds(canvas, 128, panelY, theme::kScreenWidth - 128 - kMarginX, s);

  // 最下行：注意
  canvas.setFont(theme::fontJaSmall());
  canvas.setTextDatum(bottom_left);
  if (scanner_->isPaused()) {
    canvas.setTextColor(theme::kBusy);
    canvas.drawString("一時停止中（Space で再開）", kMarginX, theme::kScreenHeight - 1);
  } else {
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("受動スキャン。クラシックは見えません", kMarginX, theme::kScreenHeight - 1);
  }
}

}  // namespace airscope
