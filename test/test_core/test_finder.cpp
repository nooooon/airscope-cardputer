#include <unity.h>

#include <cmath>

#include "core/finder.h"
#include "core/params.h"

using namespace airscope;

static void test_smoothing_and_peak() {
  FinderState s;
  s.reset(true);
  TEST_ASSERT_TRUE(s.active);
  TEST_ASSERT_FALSE(s.hasSample);
  s.addSample(-70, 1000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -70.0f, s.smoothed);  // 最初はそのまま
  s.addSample(-60, 1100);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -70.0f + params::kFinderRssiAlpha * 10.0f, s.smoothed);
  TEST_ASSERT_EQUAL_INT8(-60, s.peak);
  s.addSample(-80, 1200);
  TEST_ASSERT_EQUAL_INT8(-60, s.peak);  // 最大値は下がらない
  TEST_ASSERT_EQUAL_INT8(-80, s.last);
  TEST_ASSERT_EQUAL_UINT32(3, s.count);
  TEST_ASSERT_EQUAL_UINT32(1200, s.lastMs);

  s.reset(false);
  TEST_ASSERT_FALSE(s.active);
  TEST_ASSERT_FALSE(s.hasSample);
  TEST_ASSERT_EQUAL_UINT32(0, s.count);
}

static void test_lost_after_3s() {
  FinderState s;
  s.reset(true);
  TEST_ASSERT_TRUE(s.isLost(0));  // まだ 1 回も受けていない
  s.addSample(-50, 10000);
  TEST_ASSERT_FALSE(s.isLost(10000));
  TEST_ASSERT_FALSE(s.isLost(10000 + params::kFinderLostMs - 1));
  TEST_ASSERT_TRUE(s.isLost(10000 + params::kFinderLostMs));
}

static void test_lost_across_millis_wrap() {
  FinderState s;
  s.reset(true);
  s.addSample(-50, 0xFFFFFF00u);
  TEST_ASSERT_FALSE(s.isLost(0x00000100u));  // 512ms 後（一周をまたぐ）
  TEST_ASSERT_TRUE(s.isLost(0xFFFFFF00u + params::kFinderLostMs));
}

static void test_tone_mapping() {
  TEST_ASSERT_EQUAL_UINT32(params::kFinderToneLowHz, toneFrequencyHz(-90.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderToneHighHz, toneFrequencyHz(-30.0f));
  TEST_ASSERT_EQUAL_UINT32(1200, toneFrequencyHz(-60.0f));  // 中間
  TEST_ASSERT_EQUAL_UINT32(params::kFinderToneLowHz, toneFrequencyHz(-120.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderToneHighHz, toneFrequencyHz(0.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderToneLowHz, toneFrequencyHz(NAN));

  TEST_ASSERT_EQUAL_UINT32(params::kFinderIntervalSlowMs, toneIntervalMs(-90.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderIntervalFastMs, toneIntervalMs(-30.0f));
  TEST_ASSERT_EQUAL_UINT32(550, toneIntervalMs(-60.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderIntervalSlowMs, toneIntervalMs(-100.0f));
  TEST_ASSERT_EQUAL_UINT32(params::kFinderIntervalFastMs, toneIntervalMs(-10.0f));
  // 近づくほど高く・速く（単調）
  TEST_ASSERT_TRUE(toneFrequencyHz(-50.0f) > toneFrequencyHz(-70.0f));
  TEST_ASSERT_TRUE(toneIntervalMs(-50.0f) < toneIntervalMs(-70.0f));
}

void runFinderTests() {
  RUN_TEST(test_smoothing_and_peak);
  RUN_TEST(test_lost_after_3s);
  RUN_TEST(test_lost_across_millis_wrap);
  RUN_TEST(test_tone_mapping);
}
