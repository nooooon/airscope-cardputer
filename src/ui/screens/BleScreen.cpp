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

// RSSI の区分の見出し（params::kBleRssiEdges から作る）
void rssiLabel(size_t bucket, char* out, size_t size) {
  constexpr size_t kLast = params::kBleRssiBucketCount - 1;
  if (bucket < kLast) {
    snprintf(out, size, "%d以上", static_cast<int>(params::kBleRssiEdges[bucket]));
  } else {
    snprintf(out, size, "%d未満", static_cast<int>(params::kBleRssiEdges[kLast - 1]));
  }
}
}  // namespace

void BleScreen::onEnter() {
  scroll_ = 0;
  active_ = true;
  radioReleased_ = false;
  if (collector_ == nullptr || scanner_ == nullptr) return;
  // Wi-Fi が止まるのを待つ。時間切れでも、止まったら draw で BLE を始める
  if (!collector_->suspendRadio()) Serial.println("[UI] Wi-Fi の停止を待っています");
  startWhenRadioFree();
}

void BleScreen::startWhenRadioFree() {
  if (!active_ || radioReleased_ || !collector_->radioSuspended()) return;
  radioReleased_ = true;
  scanner_->start();
}

void BleScreen::onLeave() {
  active_ = false;
  if (scanner_ != nullptr) scanner_->stop();
  if (collector_ != nullptr) collector_->resumeRadio();
  radioReleased_ = false;
}

void BleScreen::onKey(KeyAction action) {
  if (action == KeyAction::Up && scroll_ > 0) --scroll_;
  if (action == KeyAction::Down) ++scroll_;  // 上限は draw で合わせる
}

void BleScreen::togglePause() {
  if (scanner_ == nullptr || !radioReleased_) return;  // Wi-Fi が止まるのを待っている間は何もしない
  scanner_->setPaused(snap_.failed ? false : !scanner_->isPaused());
}

const char* BleScreen::stateLabel() const {
  if (!radioReleased_) return "WAIT";
  if (snap_.failed) return "ERR";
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
    char label[16];
    rssiLabel(i, label, sizeof(label));
    canvas.drawString(label, x, ry);
    const uint16_t c = s.rssiBuckets[i];
    const int bw = c * barMax / maxCount;
    if (bw > 0) canvas.fillRect(x + kLabelW, ry + 2, bw, kRowHeight - 5, theme::colorForBleRssiBucket(i));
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
  if (collector_ == nullptr || scanner_ == nullptr) return;
  startWhenRadioFree();
  scanner_->snapshot(snap_);
  if (!radioReleased_ || snap_.failed) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(radioReleased_ ? theme::kCongested : theme::kTextDim);
    canvas.drawString(radioReleased_ ? "BLE を始められませんでした" : "Wi-Fi を止めています…",
                      theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 - 8);
    canvas.setFont(theme::fontJaSmall());
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(radioReleased_ ? "Space でやり直す   ` で戻る" : "` で戻る", theme::kScreenWidth / 2,
                      (top + theme::kScreenHeight) / 2 + 10);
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
