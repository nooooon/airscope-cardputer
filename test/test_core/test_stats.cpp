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

static RxFrameInfo info(uint32_t len, uint32_t airtime, int8_t noise, uint32_t t, bool is11b = false) {
  RxFrameInfo i;
  i.lengthBytes = len;
  i.airtimeUs = airtime;
  i.noiseFloor = noise;
  i.rxTimeUs = t;
  i.is11bRate = is11b;
  return i;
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
  addFrame(acc, dataHeader(false), info(100, 50, -95, 1000));
  addFrame(acc, dataHeader(true), info(200, 70, -93, 2000));
  addFrame(acc, ctrlHeader(subtype::kCts, 300), info(14, 39, 0, 3000));  // ノイズ 0 は数えない
  addFrame(acc, FrameHeader{}, info(10, 0, -94, 4000));                  // ヘッダー不正でもフレームは数える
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

// RTS → CTS → BlockAck の Duration は同じ区間を含むので、重なりは 1 回だけ数える
static void test_reservation_overlap_counted_once() {
  DwellAccum acc;
  // RTS：時刻 1000 に受信、送信 50µs、Duration 300 → 予約 1050〜1350
  addFrame(acc, ctrlHeader(subtype::kRts, 300), info(20, 50, 0, 1000));
  TEST_ASSERT_EQUAL_UINT64(300, acc.reservedUs);
  // CTS：時刻 1060、送信 40µs、Duration 250 → 1100〜1350（全部 RTS の予約の中）
  addFrame(acc, ctrlHeader(subtype::kCts, 250), info(14, 40, 0, 1060));
  TEST_ASSERT_EQUAL_UINT64(300, acc.reservedUs);
  // BlockAck：時刻 1300、送信 30µs、Duration 200 → 1330〜1530（1350 より後の 180µs だけ増える）
  addFrame(acc, ctrlHeader(subtype::kBlockAck, 200), info(32, 30, 0, 1300));
  TEST_ASSERT_EQUAL_UINT64(480, acc.reservedUs);
  // 離れた CTS-to-self：時刻 5000、送信 40µs、Duration 100 → そのまま 100µs 増える
  addFrame(acc, ctrlHeader(subtype::kCts, 100), info(14, 40, 0, 5000));
  TEST_ASSERT_EQUAL_UINT64(580, acc.reservedUs);
  // Duration 0 の ACK は何も足さない
  addFrame(acc, ctrlHeader(subtype::kAck, 0), info(14, 40, 0, 6000));
  TEST_ASSERT_EQUAL_UINT64(580, acc.reservedUs);
}

// 受信時刻の時計が一周しても、差で比べるので正しく数える
static void test_reservation_across_timer_wrap() {
  DwellAccum acc;
  const uint32_t t = 0xFFFFFF00u;  // 一周の 256µs 前
  addFrame(acc, ctrlHeader(subtype::kRts, 300), info(20, 0, 0, t));     // t〜t+300（一周をまたぐ）
  addFrame(acc, ctrlHeader(subtype::kCts, 400), info(14, 0, 0, t + 100));  // t+100〜t+500
  TEST_ASSERT_EQUAL_UINT64(500, acc.reservedUs);
}

// ビーコンの送信時間と、11b のレートで端末から AP へ送られたデータ
static void test_beacon_airtime_and_legacy_11b() {
  DwellAccum acc;
  FrameHeader beacon;
  beacon.valid = true;
  beacon.type = FrameType::Management;
  beacon.subtype = subtype::kBeacon;
  addFrame(acc, beacon, info(200, 100, 0, 0, true));  // ビーコンは 1Mbps でも 11b 端末ではない
  FrameHeader up = dataHeader(false);
  up.toDs = true;
  addFrame(acc, up, info(100, 50, 0, 0, true));    // 端末 → AP、QoS なしの Data、11b：数える
  addFrame(acc, up, info(100, 20, 0, 0, false));   // 端末 → AP、11g：数えない
  FrameHeader upNull = up;
  upNull.subtype = 4;                               // Null（省電力の通知）
  addFrame(acc, upNull, info(28, 300, 0, 0, true));  // 11b でも数えない
  FrameHeader upQos = up;
  upQos.subtype = 8;                                // QoS Data（11n の端末の EAPOL・DHCP など）
  addFrame(acc, upQos, info(130, 1100, 0, 0, true));  // 11b でも数えない
  FrameHeader upRetry = up;
  upRetry.retry = true;                             // 再送でレートを落とした
  addFrame(acc, upRetry, info(100, 900, 0, 0, true));  // 11b でも数えない
  FrameHeader down = dataHeader(false);
  down.fromDs = true;
  addFrame(acc, down, info(100, 50, 0, 0, true));  // AP → 端末：数えない
  TEST_ASSERT_EQUAL_UINT64(100, acc.beaconAirtimeUs);
  TEST_ASSERT_EQUAL_UINT32(1, acc.legacy11bFrames);

  acc.dwellUs = 1000;
  ChannelHistory hist;
  hist.push(acc);
  hist.push(acc);
  const ChannelMetrics m = computeMetrics(hist);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.0f, m.beaconAirtimePct);
  TEST_ASSERT_EQUAL_UINT32(2, m.legacy11bFrames);  // 2 周の合計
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
  RUN_TEST(test_reservation_overlap_counted_once);
  RUN_TEST(test_reservation_across_timer_wrap);
  RUN_TEST(test_beacon_airtime_and_legacy_11b);
  RUN_TEST(test_mean_noise);
  RUN_TEST(test_add_frame);
  RUN_TEST(test_metrics_from_history);
  RUN_TEST(test_moving_average_keeps_last_rounds);
  RUN_TEST(test_caps_and_sample_limits);
  RUN_TEST(test_channel_bss_load);
}
