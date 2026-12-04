#include <unity.h>

#include "core/ap_table.h"
#include "core/scoring.h"
#include "test_helpers.h"

using namespace airscope;

static ApTable gTable;

static void setAps(const ApInfo* aps, size_t n) {
  gTable = ApTable{};
  for (size_t i = 0; i < n; ++i) gTable.aps[gTable.count++] = aps[i];
}

static void test_weights() {
  TEST_ASSERT_EQUAL_FLOAT(1.0f, overlapWeight(0));
  TEST_ASSERT_EQUAL_FLOAT(0.75f, overlapWeight(1));
  TEST_ASSERT_EQUAL_FLOAT(0.5f, overlapWeight(-2));
  TEST_ASSERT_EQUAL_FLOAT(0.25f, overlapWeight(3));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, overlapWeight(4));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, overlapWeight(12));
}

static void test_rssi_to_linear() {
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, rssiToLinear(-100));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 10.0f, rssiToLinear(-80));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 1000.0f, rssiToLinear(-40));
}

static void test_single_ap_spreads_by_weight() {
  ApInfo aps[] = {makeAp(1, 6, -80)};  // 強さ 10
  setAps(aps, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 10.0f, s.raw[6 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 7.5f, s.raw[5 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 7.5f, s.raw[7 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 5.0f, s.raw[8 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2.5f, s.raw[3 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, s.raw[2 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.0f, s.raw[10 - 1]);
  TEST_ASSERT_EQUAL_UINT8(100, s.normalized[6 - 1]);
  TEST_ASSERT_EQUAL_UINT8(75, s.normalized[5 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.normalized[1 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[6 - 1]);
  // 0 の ch が複数ある → 最も小さい ch1
  TEST_ASSERT_EQUAL_UINT8(1, s.recommended);
}

static void test_40mhz_adds_secondary() {
  ApInfo aps[] = {makeAp(1, 1, -80, SecondChannel::Above)};  // primary 1、secondary 5
  setAps(aps, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 10.0f, s.raw[1 - 1]);
  // ch3：primary から 2（0.5）＋ secondary から 2（0.5）
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 10.0f, s.raw[3 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 10.0f, s.raw[5 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2.5f, s.raw[8 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[1 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.apCount[5 - 1]);
  TEST_ASSERT_EQUAL(5, secondaryChannel(1, SecondChannel::Above));
  TEST_ASSERT_EQUAL(9, secondaryChannel(13, SecondChannel::Below));
  TEST_ASSERT_EQUAL(0, secondaryChannel(6, SecondChannel::None));
}

static void test_recommends_quietest_channel() {
  // ch1, ch6, ch11 の 1/6/11 配置。ch11 だけ弱い → ch13 が最も空く
  ApInfo aps[] = {makeAp(1, 1, -40), makeAp(2, 6, -40), makeAp(3, 11, -85)};
  setAps(aps, 3);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(13, s.recommended);
}

static void test_no_aps() {
  gTable = ApTable{};
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(0, s.recommended);
  for (size_t i = 0; i < params::kChannelCount; ++i) {
    TEST_ASSERT_EQUAL_UINT8(0, s.normalized[i]);
  }
}

static void test_out_of_range_channel_ignored() {
  ApInfo aps[] = {makeAp(1, 14, -40), makeAp(2, 0, -40)};
  setAps(aps, 2);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(0, s.recommended);
}

void runScoringTests() {
  RUN_TEST(test_weights);
  RUN_TEST(test_rssi_to_linear);
  RUN_TEST(test_single_ap_spreads_by_weight);
  RUN_TEST(test_40mhz_adds_secondary);
  RUN_TEST(test_recommends_quietest_channel);
  RUN_TEST(test_no_aps);
  RUN_TEST(test_out_of_range_channel_ignored);
}
