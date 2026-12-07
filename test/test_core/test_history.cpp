#include <unity.h>

#include "core/history.h"

using namespace airscope;

namespace {
WaterfallHistory gHistory;

Report reportWith(uint8_t score, float util) {
  Report r;
  for (auto& j : r.channels) {
    j.score = score;
    j.hasUtil = true;
    j.utilPct = util;
  }
  r.channels[0].hasUtil = false;  // ch1 は未計測
  return r;
}
}  // namespace

static void test_push_and_age() {
  gHistory = WaterfallHistory{};
  TEST_ASSERT_NULL(gHistory.scoreAt(0));
  gHistory.push(reportWith(10, 20.4f));
  gHistory.push(reportWith(30, 120.0f));
  TEST_ASSERT_EQUAL_UINT16(2, gHistory.count);
  TEST_ASSERT_EQUAL_UINT8(30, gHistory.scoreAt(0)[5]);
  TEST_ASSERT_EQUAL_UINT8(100, gHistory.utilAt(0)[5]);  // 100 で頭打ち
  TEST_ASSERT_EQUAL_UINT8(0, gHistory.utilAt(0)[0]);    // 未計測は 0
  TEST_ASSERT_EQUAL_UINT8(10, gHistory.scoreAt(1)[5]);
  TEST_ASSERT_EQUAL_UINT8(20, gHistory.utilAt(1)[5]);
  TEST_ASSERT_NULL(gHistory.scoreAt(2));
}

static void test_wraps_around() {
  gHistory = WaterfallHistory{};
  const size_t total = params::kWaterfallRows + 5;
  for (size_t i = 0; i < total; ++i) gHistory.push(reportWith(static_cast<uint8_t>(i % 100), 0.0f));
  TEST_ASSERT_EQUAL_UINT16(params::kWaterfallRows, gHistory.count);
  TEST_ASSERT_EQUAL_UINT8((total - 1) % 100, gHistory.scoreAt(0)[3]);
  TEST_ASSERT_EQUAL_UINT8((total - params::kWaterfallRows) % 100,
                          gHistory.scoreAt(params::kWaterfallRows - 1)[3]);
  TEST_ASSERT_NULL(gHistory.scoreAt(params::kWaterfallRows));
}

void runHistoryTests() {
  RUN_TEST(test_push_and_age);
  RUN_TEST(test_wraps_around);
}
