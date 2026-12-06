#include <unity.h>

#include "core/stats.h"
#include "frame_builder.h"
#include "test_helpers.h"

using namespace airscope;

static FrameHeader dataHeader(bool retry) {
  FrameHeader h;
  h.valid = true;
  h.type = FrameType::Data;
  h.retry = retry;
  return h;
}

static FrameHeader ctrlHeader(uint8_t sub, uint16_t durationUs) {
  FrameHeader h;
  h.valid = true;
  h.type = FrameType::Control;
  h.subtype = sub;
  h.durationValid = true;
  h.durationUs = durationUs;
  return h;
}

static void test_add_frame() {
  DwellAccum acc;
  addFrame(acc, dataHeader(false), 100, 50, -95);
  addFrame(acc, dataHeader(true), 200, 70, -93);
  addFrame(acc, ctrlHeader(subtype::kCts, 300), 14, 39, 0);  // ノイズ 0 は数えない
  addFrame(acc, FrameHeader{}, 10, 0, -94);                  // ヘッダー不正でもフレームは数える
  TEST_ASSERT_EQUAL_UINT32(4, acc.frames);
  TEST_ASSERT_EQUAL_UINT32(324, acc.bytes);
  TEST_ASSERT_EQUAL_UINT64(159, acc.airtimeUs);
  TEST_ASSERT_EQUAL_UINT64(300, acc.reservedUs);
  TEST_ASSERT_EQUAL_UINT32(2, acc.dataFrames);
  TEST_ASSERT_EQUAL_UINT32(1, acc.dataRetries);
  TEST_ASSERT_EQUAL_UINT32(3, acc.noiseCount);
  TEST_ASSERT_EQUAL_INT32(-282, acc.noiseSum);
}

static void test_metrics_from_history() {
  ChannelHistory hist;
  TEST_ASSERT_EQUAL_UINT8(0, computeMetrics(hist).rounds);

  DwellAccum a;
  a.frames = 100;
  a.airtimeUs = 50000;  // 250ms の 20%
  a.reservedUs = 25000;
  a.dataFrames = 30;
  a.dataRetries = 3;
  a.noiseSum = -950;
  a.noiseCount = 10;
  a.dwellUs = 250000;
  hist.push(a);
  ChannelMetrics m = computeMetrics(hist);
  TEST_ASSERT_EQUAL_UINT8(1, m.rounds);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 400.0f, m.packetsPerSec);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, m.utilizationPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, m.reservedPct);
  TEST_ASSERT_TRUE(m.hasRetry);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, m.retryPct);
  TEST_ASSERT_TRUE(m.hasNoise);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -95.0f, m.noiseDbm);
}

static void test_moving_average_keeps_last_rounds() {
  ChannelHistory hist;
  DwellAccum busy;
  busy.airtimeUs = 250000;  // 100%
  busy.dwellUs = 250000;
  DwellAccum idle;
  idle.dwellUs = 250000;
  hist.push(busy);
  for (size_t i = 0; i < params::kAverageRounds; ++i) hist.push(idle);
  // 古い busy は押し出されて 0%
  ChannelMetrics m = computeMetrics(hist);
  TEST_ASSERT_EQUAL_UINT8(params::kAverageRounds, m.rounds);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, m.utilizationPct);
  hist.push(busy);  // 5 周のうち 1 周だけ 100% → 20%
  m = computeMetrics(hist);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f / params::kAverageRounds, m.utilizationPct);
  hist.clear();
  TEST_ASSERT_EQUAL_UINT8(0, computeMetrics(hist).rounds);
}

static void test_caps_and_sample_limits() {
  ChannelHistory hist;
  DwellAccum a;
  a.airtimeUs = 400000;  // 滞在時間より長い（A-MPDU などで多めに出た）
  a.reservedUs = 300000;
  a.dataFrames = params::kMinRetrySamples - 1;
  a.dataRetries = 5;
  a.dwellUs = 250000;
  hist.push(a);
  const ChannelMetrics m = computeMetrics(hist);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, m.utilizationPct);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, m.reservedPct);
  TEST_ASSERT_FALSE(m.hasRetry);  // サンプル不足
  TEST_ASSERT_FALSE(m.hasNoise);
}

static void test_channel_bss_load() {
  static ApTable table;
  table = ApTable{};
  ApInfo a = makeAp(1, 6, -50);
  a.hasBssLoad = true;
  a.bssLoadUtil = 51;  // 20%
  ApInfo b = makeAp(2, 6, -60);
  b.hasBssLoad = true;
  b.bssLoadUtil = 255;  // 100%
  ApInfo c = makeAp(3, 1, -60);  // BSS Load なし
  table.aps[table.count++] = a;
  table.aps[table.count++] = b;
  table.aps[table.count++] = c;
  TEST_ASSERT_EQUAL_INT16(100, channelBssLoadPct(table, 6));
  TEST_ASSERT_EQUAL_INT16(-1, channelBssLoadPct(table, 1));
  TEST_ASSERT_EQUAL_INT16(-1, channelBssLoadPct(table, 11));
}

static void test_mean_noise() {
  ChannelMetrics m[3];
  float mean = 0.0f;
  TEST_ASSERT_FALSE(meanNoiseDbm(m, 3, mean));  // データなし
  m[0].rounds = 1;
  m[0].hasNoise = true;
  m[0].noiseDbm = -96.0f;
  m[1].rounds = 1;
  m[1].hasNoise = false;  // ノイズが取れていない ch は除く
  m[1].noiseDbm = -10.0f;
  m[2].rounds = 2;
  m[2].hasNoise = true;
  m[2].noiseDbm = -90.0f;
  TEST_ASSERT_TRUE(meanNoiseDbm(m, 3, mean));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -93.0f, mean);
}

void runStatsTests() {
  RUN_TEST(test_mean_noise);
  RUN_TEST(test_add_frame);
  RUN_TEST(test_metrics_from_history);
  RUN_TEST(test_moving_average_keeps_last_rounds);
  RUN_TEST(test_caps_and_sample_limits);
  RUN_TEST(test_channel_bss_load);
}
