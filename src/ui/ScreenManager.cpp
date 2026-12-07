#include "ScreenManager.h"

#include <M5Cardputer.h>

#include "ui/screens/AnalysisScreen.h"
#include "ui/screens/ApListScreen.h"
#include "ui/screens/OverlapScreen.h"
#include "ui/screens/OverviewScreen.h"
#include "ui/screens/ReportScreen.h"
#include "ui/screens/TrafficScreen.h"
#include "ui/screens/WaterfallScreen.h"
#include "ui/theme.h"

namespace airscope {

namespace {

// 画面の実体（静的確保）
OverviewScreen gOverview;
OverlapScreen gOverlap;
ApListScreen gApList;
TrafficScreen gTraffic;
AnalysisScreen gAnalysis;
ReportScreen gReport;
WaterfallScreen gWaterfall;

// 数字キー 1〜7 に対応する画面
Screen* const gScreens[kNumberKeyScreenCount] = {
    &gOverview, &gOverlap, &gApList, &gTraffic, &gAnalysis, &gReport, &gWaterfall,
};

}  // namespace

ScreenManager::ScreenManager(M5GFX& display, DataStore& store, ICollector& collector)
    : display_(display), store_(store), collector_(collector), canvas_(&display) {
  gTraffic.setCollector(&collector_);
}

bool ScreenManager::begin() {
  canvas_.setColorDepth(16);
  if (canvas_.createSprite(theme::kScreenWidth, theme::kScreenHeight) == nullptr) {
    Serial.println("[UI] スプライトの確保に失敗");
    return false;
  }
  pollBattery();
  gScreens[current_]->onEnter();
  return true;
}

void ScreenManager::handleInput() {
  // 押されているキーの集合を作り、前回から新しく押されたキーだけを処理する。
  // （ライブラリの isChange() は押されているキーの数しか見ないので使わない）
  auto& kb = M5Cardputer.Keyboard;
  KeyMask current = 0;
  for (const auto& pos : kb.keyList()) {
    current |= keyBit(pos.y, pos.x);
  }
  const KeyMask pressed = newlyPressed(previousKeys_, current);
  previousKeys_ = current;
  if (pressed == 0) {
    return;
  }

  const bool fnHeld = kb.keysState().fn;
  for (int row = 0; row < kKeyRows; ++row) {
    for (int col = 0; col < kKeyColumns; ++col) {
      if ((pressed & keyBit(row, col)) == 0) continue;
      const KeyValue_t value = kb.getKeyValue(Point2D_t{col, row});
      dispatch(mapKeyPress(static_cast<uint8_t>(value.value_first),
                           static_cast<uint8_t>(value.value_third), fnHeld));
    }
  }
}

void ScreenManager::dispatch(const KeyEvent& ev) {
  switch (ev.action) {
    case KeyAction::None:
      return;
    case KeyAction::SwitchScreen:
      switchTo(ev.screenIndex);
      return;
    case KeyAction::TogglePause: {
      const bool paused = !collector_.isPaused();
      collector_.setPaused(paused);
      Serial.printf("[UI] 計測を%s\n", paused ? "一時停止" : "再開");
      return;
    }
    default:
      gScreens[current_]->onKey(ev.action);
      return;
  }
}

void ScreenManager::switchTo(uint8_t index) {
  if (index >= kNumberKeyScreenCount || index == current_) {
    return;
  }
  current_ = index;
  gScreens[current_]->onEnter();
  Serial.printf("[UI] 画面 %u に切り替え\n", static_cast<unsigned>(current_ + 1));
}

void ScreenManager::pollBattery() {
  batteryLevel_ = M5Cardputer.Power.getBatteryLevel();
  lastBatteryPollMs_ = millis();
}

void ScreenManager::drawStatusBar() {
  const int h = theme::kStatusBarHeight;
  canvas_.fillRect(0, 0, theme::kScreenWidth, h, theme::kStatusBarBg);

  // 左：画面番号と名前
  canvas_.setTextDatum(middle_left);
  canvas_.setFont(theme::fontMono());
  canvas_.setTextColor(theme::kHighlight);
  canvas_.drawNumber(current_ + 1, 3, h / 2);
  canvas_.setFont(theme::fontJaSmall());
  canvas_.setTextColor(theme::kText);
  canvas_.drawString(gScreens[current_]->name(), 12, h / 2);

  // 右：計測状態と電池残量（等幅）
  char right[16];
  if (batteryLevel_ >= 0) {
    snprintf(right, sizeof(right), "%3d%%", static_cast<int>(batteryLevel_));
  } else {
    snprintf(right, sizeof(right), " --%%");
  }
  canvas_.setFont(theme::fontMono());
  canvas_.setTextDatum(middle_right);
  canvas_.setTextColor(theme::kText);
  canvas_.drawString(right, theme::kScreenWidth - 3, h / 2);

  const char* state = collector_.modeLabel();
  uint16_t stateColor = theme::kFree;
  if (!collector_.isReady()) {
    state = "ERR";
    stateColor = theme::kCongested;
  } else if (collector_.isPaused()) {
    state = "PAUSE";
    stateColor = theme::kBusy;
  }
  canvas_.setTextColor(stateColor);
  const int stateRight = theme::kScreenWidth - 3 - 6 * 4 - 6;
  canvas_.drawString(state, stateRight, h / 2);

  // 警告があれば計測状態の左に「!」（詳しくはレポート画面）
  if (snapshot_.report.warnings != 0) {
    const int x = stateRight - canvas_.textWidth(state) - 8;
    canvas_.fillRect(x - 2, 1, 9, h - 2, theme::kWarning);
    canvas_.setTextDatum(middle_center);
    canvas_.setTextColor(theme::kBackground);
    canvas_.drawString("!", x + 2, h / 2);
  }
}

void ScreenManager::drawFrame() {
  if (millis() - lastBatteryPollMs_ >= theme::kBatteryPollMs) {
    pollBattery();
  }
  store_.snapshot(snapshot_);
  canvas_.fillScreen(theme::kBackground);
  drawStatusBar();
  gScreens[current_]->draw(canvas_, theme::kStatusBarHeight, snapshot_);
  canvas_.pushSprite(&display_, 0, 0);
}

}  // namespace airscope
