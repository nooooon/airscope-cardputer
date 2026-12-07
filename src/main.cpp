// 起動とタスク生成のみを行う。
#include <M5Cardputer.h>

#ifdef AIRSCOPE_USE_SCAN_COLLECTOR
#include "collect/ScanCollector.h"
#else
#include "collect/SnifferCollector.h"
#endif
#include "ble/BleScanner.h"
#include "data/DataStore.h"
#include "ui/ScreenManager.h"
#include "ui/theme.h"

namespace {

constexpr uint32_t kUiTaskStackSize = 8192;
constexpr UBaseType_t kUiTaskPriority = 1;
constexpr BaseType_t kUiCore = 1;

airscope::ScreenManager* gScreenManager = nullptr;
TaskHandle_t gUiTask = nullptr;

#ifdef AIRSCOPE_MONITOR_LOG
// 監視ログ（ビルドフラグ AIRSCOPE_MONITOR_LOG のときだけ）：空きヒープとスタックの残りを定期的に出す
constexpr uint32_t kMonitorPeriodMs = 10000;
constexpr uint32_t kMonitorTaskStackSize = 3072;

void monitorTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(kMonitorPeriodMs));
    Serial.printf("[MON] t=%us free=%u min=%u largest=%u ui_stack=%u\n",
                  static_cast<unsigned>(millis() / 1000), static_cast<unsigned>(ESP.getFreeHeap()),
                  static_cast<unsigned>(ESP.getMinFreeHeap()),
                  static_cast<unsigned>(ESP.getMaxAllocHeap()),
                  static_cast<unsigned>(gUiTask != nullptr ? uxTaskGetStackHighWaterMark(gUiTask) : 0));
  }
}
#endif

// 大きいので静的領域に置く
airscope::DataStore gStore;
#ifdef AIRSCOPE_USE_SCAN_COLLECTOR
airscope::ScanCollector gCollector;  // P1：パッシブスキャン（比較・切り分け用）
#else
airscope::SnifferCollector gCollector;  // P2：巡回受信
#endif

airscope::BleScanner gBle;  // P4：BLE 画面を開いている間だけスキャンする

// UI タスク（Core 1）：キー入力は kInputPeriodMs ごと、描画は kFramePeriodMs ごとに行う
void uiTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(airscope::theme::kInputPeriodMs);
  constexpr uint32_t kInputsPerFrame = airscope::theme::kFramePeriodMs / airscope::theme::kInputPeriodMs;
  uint32_t tick = 0;
  for (;;) {
    M5Cardputer.update();
    gScreenManager->handleInput();
    if (tick == 0) gScreenManager->drawFrame();
    tick = (tick + 1) % kInputsPerFrame;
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

  if (!gBle.begin()) {
    Serial.println("[MAIN] BLE の準備に失敗");
  }
  static airscope::ScreenManager screenManager(M5Cardputer.Display, gStore, gCollector, gBle);
  if (!screenManager.begin()) {
    Serial.println("[MAIN] 画面の初期化に失敗");
    return;
  }
  gScreenManager = &screenManager;

  xTaskCreatePinnedToCore(uiTask, "ui", kUiTaskStackSize, nullptr, kUiTaskPriority, &gUiTask,
                          kUiCore);
  Serial.printf("[MAIN] free heap: %u\n", static_cast<unsigned>(ESP.getFreeHeap()));
#ifdef AIRSCOPE_MONITOR_LOG
  xTaskCreatePinnedToCore(monitorTask, "mon", kMonitorTaskStackSize, nullptr, kUiTaskPriority,
                          nullptr, kUiCore);
#endif
}

void loop() {
  // 処理はすべてタスクで行う
  vTaskDelete(nullptr);
}
