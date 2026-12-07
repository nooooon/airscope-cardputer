#include "FinderScreen.h"

#include <M5Cardputer.h>

#include <cmath>

#include "core/finder.h"
#include "ui/text_util.h"
#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kMarginX = 4;
constexpr int kBarHeight = 12;
constexpr uint8_t kVolumeMax = 255;  // M5 の Speaker の音量の最大値
}  // namespace

void FinderScreen::onEnter() {
  lastToneMs_ = 0;
  applyVolume();
  if (collector_ != nullptr && collector_->supportsFinder()) {
    collector_->startFinder(target_.bssid, target_.channel);
  }
}

void FinderScreen::onLeave() {
  M5Cardputer.Speaker.stop();
  if (collector_ != nullptr) collector_->stopFinder();
}

void FinderScreen::onKey(KeyAction action) {
  if (action == KeyAction::Left && volume_ > 0) --volume_;
  if (action == KeyAction::Right && volume_ < params::kFinderVolumeSteps) ++volume_;
  applyVolume();
}

void FinderScreen::applyVolume() {
  M5Cardputer.Speaker.setVolume(static_cast<uint8_t>(volume_ * kVolumeMax / params::kFinderVolumeSteps));
}

// 目標が見えている間、RSSI に応じた間隔で短い音を鳴らす
void FinderScreen::playTone(const Snapshot& data) {
  const FinderState& f = data.finder;
  const uint32_t now = millis();
  if (volume_ == 0 || !f.active || f.isLost(now) || collector_->isPaused()) return;
  if (lastToneMs_ != 0 && now - lastToneMs_ < toneIntervalMs(f.smoothed)) return;
  M5Cardputer.Speaker.tone(static_cast<float>(toneFrequencyHz(f.smoothed)), params::kFinderToneMs);
  lastToneMs_ = now;
}

void FinderScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  canvas.setTextDatum(top_left);
  if (collector_ == nullptr || !collector_->supportsFinder()) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("巡回受信のときだけ使えます", theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 - 8);
    canvas.setFont(theme::fontJaSmall());
    canvas.drawString("` で戻る", theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2 + 10);
    return;
  }
  playTone(data);

  // SSID と ch
  char text[48];
  char fitted[48];
  canvas.setFont(theme::fontJa());
  canvas.setTextColor(target_.ssid[0] ? theme::kHighlight : theme::kTextDim);
  fitText(canvas, target_.ssid[0] ? target_.ssid : theme::kHiddenSsidLabel, theme::kScreenWidth - 50, fitted,
          sizeof(fitted));
  canvas.drawString(fitted, kMarginX, top + 2);
  canvas.setFont(theme::fontMono());
  canvas.setTextDatum(top_right);
  canvas.setTextColor(theme::kTextDim);
  snprintf(text, sizeof(text), "ch%u", static_cast<unsigned>(target_.channel));
  canvas.drawString(text, theme::kScreenWidth - kMarginX, top + 4);

  const FinderState& f = data.finder;
  const uint32_t now = millis();
  const bool lost = f.isLost(now);
  const int centerY = top + 44;

  // 大きな RSSI
  canvas.setTextDatum(middle_center);
  if (!f.hasSample) {
    canvas.setFont(theme::fontJa());
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString("ビーコンを待っています…", theme::kScreenWidth / 2, centerY);
  } else {
    const int rssi = static_cast<int>(std::lround(f.smoothed));
    canvas.setFont(theme::fontMono());
    canvas.setTextSize(4);
    canvas.setTextColor(lost ? theme::kTextDim : theme::kHighlight);
    snprintf(text, sizeof(text), "%d", rssi);
    canvas.drawString(text, theme::kScreenWidth / 2 - 14, centerY);
    canvas.setTextSize(1);
    canvas.setFont(theme::fontJa());
    canvas.drawString("dBm", theme::kScreenWidth / 2 + 56, centerY + 6);
  }

  // 近さの棒（-90〜-30dBm）
  const int barY = top + 70;
  const int barW = theme::kScreenWidth - kMarginX * 2;
  canvas.drawRect(kMarginX, barY, barW, kBarHeight, theme::kTextDim);
  if (f.hasSample && !lost) {
    const float t = (f.smoothed - params::kFinderWeakDbm) / (params::kFinderStrongDbm - params::kFinderWeakDbm);
    const float clamped = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    const int w = static_cast<int>(clamped * (barW - 2));
    if (w > 0) canvas.fillRect(kMarginX + 1, barY + 1, w, kBarHeight - 2, theme::colorForCloseness(clamped));
  }

  // 下段：状態・最大値・音量
  const int infoY = barY + kBarHeight + 4;
  canvas.setTextDatum(top_left);
  canvas.setFont(theme::fontJaSmall());
  if (collector_->isPaused()) {
    canvas.setTextColor(theme::kBusy);
    canvas.drawString("一時停止中（Space で再開）", kMarginX, infoY);
  } else if (f.hasSample && lost) {
    canvas.setTextColor(theme::kCongested);
    snprintf(text, sizeof(text), "見失った（%u秒ビーコンなし）",
             static_cast<unsigned>(params::kFinderLostMs / 1000));
    canvas.drawString(text, kMarginX, infoY);
  } else if (f.hasSample) {
    canvas.setTextColor(theme::kText);
    snprintf(text, sizeof(text), "最大 %d dBm   受信 %u回", static_cast<int>(f.peak), static_cast<unsigned>(f.count));
    canvas.drawString(text, kMarginX, infoY);
  }
  canvas.setTextColor(theme::kTextDim);
  if (volume_ == 0) {
    snprintf(text, sizeof(text), "音量 消音  , / で変更   ` で戻る");
  } else {
    snprintf(text, sizeof(text), "音量 %u/%u  , / で変更   ` で戻る", static_cast<unsigned>(volume_),
             static_cast<unsigned>(params::kFinderVolumeSteps));
  }
  canvas.drawString(text, kMarginX, infoY + 13);
}

}  // namespace airscope
