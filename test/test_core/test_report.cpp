#include <unity.h>

#include "core/report.h"
#include "test_helpers.h"

using namespace airscope;

namespace {

ApTable tableWith(uint8_t channel) {
  ApTable t;
  t.aps[t.count++] = makeAp(1, channel, -60);
  return t;
}

// 混雑スコアを直接入れる（ch1〜13）
ChannelScores scoresOf(const uint8_t (&s)[params::kChannelCount]) {
  ChannelScores c;
  for (size_t i = 0; i < params::kChannelCount; ++i) c.score[i] = s[i];
  return c;
}

ChannelMetrics measured(float util, float reserved) {
  ChannelMetrics m;
  m.rounds = 1;
  m.utilizationPct = util;
  m.reservedPct = reserved;
  return m;
}

}  // namespace

static void test_weighted_score_uses_larger_of_util_and_reserved() {
  const uint8_t s[13] = {0, 0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0};
  ChannelMetrics m[13];
  m[5] = measured(20.0f, 40.0f);
  m[5].hasRetry = true;
  m[5].retryPct = 10.0f;
  Report r;
  computeReport(scoresOf(s), m, tableWith(6), r);
  const ChannelJudgement& j = r.channels[5];
  TEST_ASSERT_TRUE(j.hasUtil);
  TEST_ASSERT_TRUE(j.utilFromReserved);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 40.0f, j.utilPct);
  TEST_ASSERT_EQUAL_UINT8(38, j.score);  // 0.4×50 + 0.4×40 + 0.2×10
}

static void test_missing_values_reweight() {
  const uint8_t s[13] = {0, 0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0};
  ChannelMetrics m[13];
  m[5] = measured(30.0f, 0.0f);  // 再送はサンプル不足
  Report r;
  computeReport(scoresOf(s), m, tableWith(6), r);
  TEST_ASSERT_FALSE(r.channels[5].hasRetry);
  TEST_ASSERT_EQUAL_UINT8(40, r.channels[5].score);  // (0.4×50 + 0.4×30) / 0.8

  // 巡回前の ch（rounds 0）とスキャン方式（metrics なし）は混雑スコアだけ
  TEST_ASSERT_EQUAL_UINT8(0, r.channels[0].score);
  Report scan;
  computeReport(scoresOf(s), nullptr, tableWith(6), scan);
  TEST_ASSERT_EQUAL_UINT8(50, scan.channels[5].score);
  TEST_ASSERT_FALSE(scan.channels[5].hasUtil);
}

static void test_prefers_1_6_11_within_margin() {
  // 最小は ch3（0）。ch1 との差が 10 以内なら ch1 を推奨する
  const uint8_t near[13] = {10, 40, 0, 40, 40, 20, 40, 40, 40, 40, 30, 40, 40};
  Report r;
  computeReport(scoresOf(near), nullptr, tableWith(13), r);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(3, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  TEST_ASSERT_TRUE(preferredOverLowest(r));

  const uint8_t far[13] = {11, 40, 0, 40, 40, 20, 40, 40, 40, 40, 30, 40, 40};
  computeReport(scoresOf(far), nullptr, tableWith(13), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.recommended);
  TEST_ASSERT_FALSE(preferredOverLowest(r));

  // 最小が 1・6・11 のどれかなら、そのまま
  const uint8_t on6[13] = {30, 40, 25, 40, 40, 20, 40, 40, 40, 40, 30, 40, 40};
  computeReport(scoresOf(on6), nullptr, tableWith(13), r);
  TEST_ASSERT_EQUAL_UINT8(6, r.recommended);
}

static void test_avoid_channels() {
  const uint8_t s[13] = {0, 10, 10, 10, 10, 10, 10, 10, 95, 49, 60, 70, 90};
  Report r;
  computeReport(scoresOf(s), nullptr, tableWith(1), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT8(9, r.avoid[0]);
  TEST_ASSERT_EQUAL_UINT8(13, r.avoid[1]);
  TEST_ASSERT_EQUAL_UINT8(12, r.avoid[2]);

  const uint8_t calm[13] = {0, 10, 10, 10, 10, 10, 10, 10, 10, 49, 10, 10, 10};
  computeReport(scoresOf(calm), nullptr, tableWith(1), r);
  TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);
}

static void test_reasons_and_warnings() {
  const uint8_t s[13] = {0, 0, 0, 60, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  ChannelMetrics m[13];
  for (int i = 0; i < 3; ++i) {
    m[i] = measured(0.0f, 0.0f);
    m[i].hasNoise = true;
    m[i].noiseDbm = -95.0f;
  }
  m[3] = measured(35.0f, 0.0f);
  m[3].hasRetry = true;
  m[3].retryPct = 12.0f;
  m[3].hasNoise = true;
  m[3].noiseDbm = -85.0f;  // 平均 -92.5 より 7.5dB 高い
  m[3].legacy11bFrames = params::kLegacy11bMinFrames;
  m[3].beaconAirtimePct = 12.0f;

  ApTable t = tableWith(4);
  ApInfo bOnly = makeAp(2, 8, -70);
  bOnly.phyB = true;
  t.aps[t.count++] = bOnly;

  ChannelScores sc = scoresOf(s);
  sc.overlapCount[3] = 4;  // ch4 が primary の AP は 1 台でも、重なるのは 4 台
  Report r;
  computeReport(sc, m, t, r);
  const uint16_t ch4 = r.channels[3].reasons;
  TEST_ASSERT_TRUE(ch4 & kReasonStrongAps);
  TEST_ASSERT_TRUE(ch4 & kReasonHighUtil);
  TEST_ASSERT_TRUE(ch4 & kReasonHighRetry);
  TEST_ASSERT_TRUE(ch4 & kReasonHighNoise);
  TEST_ASSERT_TRUE(ch4 & kReasonLegacy11b);
  TEST_ASSERT_TRUE(ch4 & kReasonBeaconHeavy);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 7.5f, r.channels[3].noiseDiffDb);
  TEST_ASSERT_EQUAL_UINT8(4, r.channels[3].overlapApCount);  // 「強い AP が多い」の台数
  TEST_ASSERT_EQUAL_UINT16(kReasonLegacy11b, r.channels[7].reasons);  // 11b だけの AP
  TEST_ASSERT_EQUAL_UINT16(0, r.channels[0].reasons);
  TEST_ASSERT_EQUAL_UINT16(kWarningMask, r.warnings);
}

static void test_no_data_is_invalid() {
  const uint8_t s[13] = {};
  Report r;
  ApTable empty;
  computeReport(scoresOf(s), nullptr, empty, r);
  TEST_ASSERT_FALSE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(0, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);

  // AP が無くても計測値があれば判定する
  ChannelMetrics m[13];
  for (auto& x : m) x = measured(50.0f, 0.0f);
  m[4] = measured(5.0f, 0.0f);
  computeReport(scoresOf(s), m, empty, r);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(5, r.lowestChannel);
}

void runReportTests() {
  RUN_TEST(test_weighted_score_uses_larger_of_util_and_reserved);
  RUN_TEST(test_missing_values_reweight);
  RUN_TEST(test_prefers_1_6_11_within_margin);
  RUN_TEST(test_avoid_channels);
  RUN_TEST(test_reasons_and_warnings);
  RUN_TEST(test_no_data_is_invalid);
}
