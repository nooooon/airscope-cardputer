// 起動とタスク生成のみを行う。
#include <M5Cardputer.h>

#ifdef AIRSCOPE_USE_SCAN_COLLECTOR
#include "collect/ScanCollector.h"
#else
#include "collect/SnifferCollector.h"
#endif
#include "data/DataStore.h"
#include "ui/ScreenManager.h"
#include "ui/theme.h"

namespace {

constexpr uint32_t kUiTaskStackSize = 8192;
constexpr UBaseType_t kUiTaskPriority = 1;
constexpr BaseType_t kUiCore = 1;

airscope::ScreenManager* gScreenManager = nullptr;

// 大きいので静的領域に置く
airscope::DataStore gStore;
#ifdef AIRSCOPE_USE_SCAN_COLLECTOR
airscope::ScanCollector gCollector;  // P1：パッシブスキャン（比較・切り分け用）
#else
airscope::SnifferCollector gCollector;  // P2：巡回受信
#endif

// UI タスク（Core 1）：キー入力と描画を一定周期で行う
void uiTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(airscope::theme::kFramePeriodMs);
  for (;;) {
    M5Cardputer.update();
    gScreenManager->handleInput();
    gScreenManager->drawFrame();
    vTaskDelayUntil(&lastWake, period);
  }
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  Serial.begin(115200);
  auto& display = M5Cardputer.Display;
  // M5GFX 0.3 以降は起動時点で横向き（240×135）になっている。
  // 古い版は縦向きで始まるので、そのときだけ横向きに回す。
  if (display.width() < display.height()) {
    display.setRotation(1);
  }
  display.fillScreen(airscope::theme::kBackground);
  Serial.printf("[MAIN] boot (display %dx%d)\n", static_cast<int>(display.width()),
                static_cast<int>(display.height()));

  if (!gStore.begin()) {
    Serial.println("[MAIN] DataStore の初期化に失敗");
    return;
  }
  if (!gCollector.begin(gStore)) {
    Serial.println("[MAIN] 収集の開始に失敗");
  }

  static airscope::ScreenManager screenManager(M5Cardputer.Display, gStore, gCollector);
  if (!screenManager.begin()) {
    Serial.println("[MAIN] 画面の初期化に失敗");
    return;
  }
  gScreenManager = &screenManager;

  xTaskCreatePinnedToCore(uiTask, "ui", kUiTaskStackSize, nullptr, kUiTaskPriority, nullptr,
                          kUiCore);
  Serial.printf("[MAIN] free heap: %u\n", static_cast<unsigned>(ESP.getFreeHeap()));
}

void loop() {
  // 処理はすべてタスクで行う
  vTaskDelete(nullptr);
}
