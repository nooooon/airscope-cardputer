#include "ScreenManager.h"

#include <M5Cardputer.h>

#include "ui/screens/ApListScreen.h"
#include "ui/screens/OverlapScreen.h"
#include "ui/screens/OverviewScreen.h"
#include "ui/screens/PlaceholderScreen.h"
#include "ui/theme.h"

namespace airscope {

namespace {

// 画面の実体（静的確保）
OverviewScreen gOverview;
OverlapScreen gOverlap;
ApListScreen gApList;
PlaceholderScreen gTraffic{"トラフィック", "P2で実装予定"};
PlaceholderScreen gAnalysis{"解析", "P2で実装予定"};
PlaceholderScreen gReport{"レポート", "P3で実装予定"};
PlaceholderScreen gWaterfall{"ウォーターフォール", "P3で実装予定"};

// 数字キー 1〜7 に対応する画面
Screen* const gScreens[kNumberKeyScreenCount] = {
    &gOverview, &gOverlap, &gApList, &gTraffic, &gAnalysis, &gReport, &gWaterfall,
};

}  // namespace

ScreenManager::ScreenManager(M5GFX& display, DataStore& store, ICollector& collector)
    : display_(display), store_(store), collector_(collector), canvas_(&display) {}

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
  auto& kb = M5Cardputer.Keyboard;
  if (!kb.isChange() || !kb.isPressed()) {
    return;
  }
  const auto& state = kb.keysState();

  // Fn と組み合わせたキー（Fn+; などの矢印、Fn+` の ESC）
  if (state.up) dispatch({KeyAction::Up, 0});
  if (state.down) dispatch({KeyAction::Down, 0});
  if (state.left) dispatch({KeyAction::Left, 0});
  if (state.right) dispatch({KeyAction::Right, 0});
  if (state.esc) dispatch({KeyAction::Back, 0});
  if (state.enter) dispatch({KeyAction::Enter, 0});

  for (char c : state.word) {
    dispatch(mapKey(c));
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

  const bool paused = collector_.isPaused();
  const char* state = paused ? "PAUSE" : "SCAN";
  canvas_.setTextColor(paused ? theme::kBusy : theme::kFree);
  canvas_.drawString(state, theme::kScreenWidth - 3 - 6 * 4 - 6, h / 2);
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
