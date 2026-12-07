#include "ScreenManager.h"

#include <M5Cardputer.h>

#include "ui/screens/AnalysisScreen.h"
#include "ui/screens/ApListScreen.h"
#include "ui/screens/BleScreen.h"
#include "ui/screens/FinderScreen.h"
#include "ui/screens/OverlapScreen.h"
#include "ui/screens/OverviewScreen.h"
#include "ui/screens/ReportScreen.h"
#include "ui/screens/TrafficScreen.h"
#include "ui/screens/WaterfallScreen.h"
#include "ui/ScreenIds.h"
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

FinderScreen gFinder;
BleScreen gBle;

// 並びは ui/ScreenIds.h（ヘルプの文言の表と同じ順）
Screen* const gScreens[kScreenCount] = {
    &gOverview, &gOverlap, &gApList, &gTraffic, &gAnalysis, &gReport, &gWaterfall, &gFinder, &gBle,
};

}  // namespace

ScreenManager::ScreenManager(M5GFX& display, DataStore& store, ICollector& collector, BleScanner& ble)
    : display_(display), store_(store), collector_(collector), ble_(ble), canvas_(&display) {
  gBle.setSources(&collector_, &ble_);
  gTraffic.setCollector(&collector_);
  gFinder.setCollector(&collector_);
}

bool ScreenManager::begin() {
  canvas_.setColorDepth(16);
  if (canvas_.createSprite(theme::kScreenWidth, theme::kScreenHeight) == nullptr) {
    Serial.println("[UI] スプライトの確保に失敗");
    return false;
  }
  pollBattery();
  hintStartMs_ = millis();
  gScreens[current_]->onEnter();
  return true;
}

void ScreenManager::handleInput() {
  // 押されているキーの集合を作り、新しく押されたキーだけを処理する（チャタリングは KeyDebouncer で除く）。
  // （ライブラリの isChange() は押されているキーの数しか見ないので使わない）
  auto& kb = M5Cardputer.Keyboard;
  KeyMask current = 0;
  for (const auto& pos : kb.keyList()) {
    current |= keyBit(pos.y, pos.x);
  }
  const KeyMask pressed = keys_.update(current);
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
  if (help_.isOpen()) {
    dispatchHelp(ev);
    return;
  }
  switch (ev.action) {
    case KeyAction::None:
      return;
    case KeyAction::SwitchScreen:
      switchTo(ev.screenIndex);
      return;
    case KeyAction::TogglePause: {
      if (current_ == kBleIndex) {
        gBle.togglePause();
        return;
      }
      const bool paused = !collector_.isPaused();
      collector_.setPaused(paused);
      Serial.printf("[UI] 計測を%s\n", paused ? "一時停止" : "再開");
      return;
    }
    case KeyAction::Finder: {
      // AP 一覧（一覧・詳細）で選んでいる AP を探す
      FinderTarget target;
      if (current_ == kApListIndex && gApList.finderTarget(target)) {
        gFinder.setTarget(target);
        switchTo(kFinderIndex);
      }
      return;
    }
    case KeyAction::Ble:
      switchTo(kBleIndex);
      return;
    case KeyAction::Help:
      help_.open(current_);
      Serial.println("[UI] ヘルプを開く");
      return;
    case KeyAction::Back:
      if (current_ >= kNumberKeyScreenCount) {
        switchTo(previous_);
        return;
      }
      gScreens[current_]->onKey(ev.action);
      return;
    default:
      gScreens[current_]->onKey(ev.action);
      return;
  }
}

// ヘルプを開いている間のキー。下の画面の設定は変えない（見えないところで変わらないように）
void ScreenManager::dispatchHelp(const KeyEvent& ev) {
  switch (ev.action) {
    case KeyAction::Help:
    case KeyAction::Back:
      help_.close();
      Serial.println("[UI] ヘルプを閉じる");
      return;
    case KeyAction::Up:
    case KeyAction::Down:
      help_.onKey(ev.action);
      return;
    case KeyAction::SwitchScreen:
      help_.close();
      switchTo(ev.screenIndex);
      return;
    case KeyAction::Ble:
      help_.close();
      switchTo(kBleIndex);
      return;
    default:
      return;  // Enter、, /、Space、f は使わない
  }
}

void ScreenManager::switchTo(uint8_t index) {
  if (index >= kScreenCount || index == current_) {
    return;
  }
  gScreens[current_]->onLeave();
  if (current_ < kNumberKeyScreenCount) previous_ = current_;
  current_ = index;
  gScreens[current_]->onEnter();
  Serial.printf("[UI] 画面 %c に切り替え\n", kScreenKeys[current_]);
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
  const char key[2] = {help_.isOpen() ? 'h' : kScreenKeys[current_], '\0'};
  canvas_.drawString(key, 3, h / 2);
  canvas_.setFont(theme::fontJaSmall());
  canvas_.setTextColor(theme::kText);
  const char* name = help_.isOpen() ? "ヘルプ" : gScreens[current_]->name();
  canvas_.drawString(name, 12, h / 2);
  // 起動してしばらくは、ヘルプの開き方を出す
  if (!help_.isOpen() && millis() - hintStartMs_ < theme::kHelpHintMs) {
    canvas_.setTextColor(theme::kTextDim);
    canvas_.drawString("h:ヘルプ", 12 + canvas_.textWidth(name) + 8, h / 2);
  }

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
  if (current_ == kBleIndex) {
    // BLE 画面の間は Wi-Fi を止めているので、BLE の状態を出す
    state = gBle.stateLabel();
    if (state[0] == 'E') {
      stateColor = theme::kCongested;
    } else if (state[0] == 'P' || state[0] == 'W') {
      stateColor = theme::kBusy;
    }
  } else if (!collector_.isReady()) {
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
  // ヘルプを開いていても下の画面は描く（BLE の開始待ちや AP 探索の音は draw で進むため）
  gScreens[current_]->draw(canvas_, theme::kStatusBarHeight, snapshot_);
  help_.draw(canvas_, theme::kStatusBarHeight, gScreens[current_]->name());
  canvas_.pushSprite(&display_, 0, 0);
}

}  // namespace airscope
