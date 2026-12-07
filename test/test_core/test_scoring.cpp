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

static void test_ap_strength() {
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, apStrength(-100));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, apStrength(-90));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, apStrength(-80));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f, apStrength(-70));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, apStrength(-50));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, apStrength(-30));
}

// 強い AP 3 台分で 100、それ以上は頭打ち。空いていれば低いまま
static void test_absolute_score() {
  ApInfo one[] = {makeAp(1, 6, -70)};  // 強さ 0.5
  setAps(one, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(17, s.score[6 - 1]);  // 0.5 / 3 × 100
  TEST_ASSERT_EQUAL_UINT8(0, s.score[1 - 1]);

  ApInfo many[] = {makeAp(1, 6, -40), makeAp(2, 6, -45), makeAp(3, 6, -50), makeAp(4, 6, -60)};
  setAps(many, 4);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(100, s.score[6 - 1]);  // 3.75 台分 → 頭打ち
  TEST_ASSERT_EQUAL_UINT8(94, s.score[5 - 1]);   // 3.75 × 0.75 = 2.8125 → 93.75
  TEST_ASSERT_EQUAL_UINT8(4, s.overlapCount[5 - 1]);  // ch5 が primary の AP は 0 台だが、重なるのは 4 台
  TEST_ASSERT_EQUAL_UINT8(0, s.apCount[5 - 1]);

  // -90dBm 以下の AP は強さ 0 なので重なる数に入れない
  ApInfo weak[] = {makeAp(1, 6, -95)};
  setAps(weak, 1);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[6 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[6 - 1]);
}

static void test_single_ap_spreads_by_weight() {
  ApInfo aps[] = {makeAp(1, 6, -50)};  // 強さ 1
  setAps(aps, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[6 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.75f, s.raw[5 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.75f, s.raw[7 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f, s.raw[8 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, s.raw[3 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, s.raw[2 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, s.raw[10 - 1]);
  TEST_ASSERT_EQUAL_UINT8(33, s.score[6 - 1]);
  TEST_ASSERT_EQUAL_UINT8(25, s.score[5 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.score[1 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[6 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.apCount[5 - 1]);
  // 重なる AP の数：ch3〜9 に効く（差 4 以上の ch2・ch10 には効かない）
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[5 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[3 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[9 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[2 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[10 - 1]);
  // 0 の ch が複数ある → 最も小さい ch1
  TEST_ASSERT_EQUAL_UINT8(1, s.recommended);
}

static void test_40mhz_adds_secondary() {
  ApInfo aps[] = {makeAp(1, 1, -50, SecondChannel::Above)};  // primary 1、secondary 5
  setAps(aps, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[1 - 1]);
  // ch3：primary から 2（0.5）＋ secondary から 2（0.5）
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[3 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[5 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, s.raw[8 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[1 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.apCount[5 - 1]);
  // primary と secondary の両方が効く ch でも 1 台と数える。secondary の先（ch8）にも効く
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[3 - 1]);
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[8 - 1]);
  TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[9 - 1]);
  TEST_ASSERT_EQUAL(5, secondaryChannel(1, SecondChannel::Above));
  TEST_ASSERT_EQUAL(9, secondaryChannel(13, SecondChannel::Below));
  TEST_ASSERT_EQUAL(0, secondaryChannel(6, SecondChannel::None));
}

static void test_40mhz_below_and_out_of_range_secondary() {
  // ch13 Below：secondary は ch9
  ApInfo below[] = {makeAp(1, 13, -50, SecondChannel::Below)};
  setAps(below, 1);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[9 - 1]);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[11 - 1]);  // 13 から 2（0.5）＋ 9 から 2（0.5）
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, s.raw[6 - 1]);

  // ch11 Above：secondary は ch15（範囲外）。範囲内の ch には裾だけ加わる
  ApInfo above[] = {makeAp(2, 11, -50, SecondChannel::Above)};
  setAps(above, 1);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL(15, secondaryChannel(11, SecondChannel::Above));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f + 0.0f, s.raw[11 - 1]);  // 15 から 4（0）
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f + 0.5f, s.raw[13 - 1]);  // 11 から 2（0.5）＋ 15 から 2（0.5）
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.75f + 0.25f, s.raw[12 - 1]);  // 11 から 1 ＋ 15 から 3
  TEST_ASSERT_EQUAL_UINT8(1, s.recommended);

  // ch1 Below：secondary は -3（範囲外）
  ApInfo low[] = {makeAp(3, 1, -50, SecondChannel::Below)};
  setAps(low, 1);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL(-3, secondaryChannel(1, SecondChannel::Below));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, s.raw[1 - 1]);  // -3 から 4（0）
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.0f, s.raw[5 - 1]);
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
    TEST_ASSERT_EQUAL_UINT8(0, s.score[i]);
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
  RUN_TEST(test_ap_strength);
  RUN_TEST(test_absolute_score);
  RUN_TEST(test_single_ap_spreads_by_weight);
  RUN_TEST(test_40mhz_adds_secondary);
  RUN_TEST(test_40mhz_below_and_out_of_range_secondary);
  RUN_TEST(test_recommends_quietest_channel);
  RUN_TEST(test_no_aps);
  RUN_TEST(test_out_of_range_channel_ignored);
}
