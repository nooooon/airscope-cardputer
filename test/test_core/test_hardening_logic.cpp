// 境界・異常な入力のテスト（stats・scoring・report・stations・ap_traffic・ap_table・history）。
// MAC アドレスはダミー値。
#include <unity.h>

#include <cstdint>
#include <cstring>

#include "core/ap_table.h"
#include "core/ap_traffic.h"
#include "core/history.h"
#include "core/report.h"
#include "core/scoring.h"
#include "core/stations.h"
#include "core/stats.h"
#include "test_helpers.h"

using namespace airscope;

namespace {

FrameHeader ctrl(uint8_t sub, uint16_t durationUs) {
  FrameHeader h;
  h.valid = true;
  h.type = FrameType::Control;
  h.subtype = sub;
  h.durationValid = true;
  h.durationUs = durationUs;
  return h;
}

FrameHeader data(uint8_t sub, bool toDs, bool fromDs, bool retry) {
  FrameHeader h;
  h.valid = true;
  h.type = FrameType::Data;
  h.subtype = sub;
  h.toDs = toDs;
  h.fromDs = fromDs;
  h.retry = retry;
  return h;
}

RxFrameInfo at(uint32_t t, uint32_t airtime = 0, int8_t noise = 0, bool is11b = false) {
  RxFrameInfo i;
  i.lengthBytes = 10;
  i.airtimeUs = airtime;
  i.noiseFloor = noise;
  i.rxTimeUs = t;
  i.is11bRate = is11b;
  return i;
}

ChannelScores scoresOf(const uint8_t (&s)[params::kChannelCount]) {
  ChannelScores c;
  for (size_t i = 0; i < params::kChannelCount; ++i) c.score[i] = s[i];
  return c;
}

ApTable gTable;
StationTable gStations;

ApTable& tableOnChannel(uint8_t channel) {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, channel, -60);
  return gTable;
}

struct Mac {
  uint8_t b[6];
};
Mac sta(uint16_t id) {
  return Mac{{0x02, 0x00, 0x00, 0x01, static_cast<uint8_t>(id >> 8), static_cast<uint8_t>(id)}};
}
Mac bss(uint8_t id) { return Mac{{0x02, 0x00, 0x00, 0x00, 0x00, id}}; }

}  // namespace

// --- stats ---

static void test_stats_reservation_wrap_variants() {
  // 前の予約は一周の前に終わり、次は一周の後：両方とも全部数える
  DwellAccum a;
  addFrame(a, ctrl(subtype::kRts, 100), at(0xFFFFFF00u));
  addFrame(a, ctrl(subtype::kCts, 50), at(0x10));
  TEST_ASSERT_EQUAL_UINT64(150, a.reservedUs);

  // 一周をまたぐ予約（0xFFFFFFF0〜984）の中に、一周の後の CTS（256〜456）が入る
  DwellAccum b;
  addFrame(b, ctrl(subtype::kRts, 1000), at(0xFFFFFFF0u));
  TEST_ASSERT_EQUAL_UINT64(1000, b.reservedUs);
  addFrame(b, ctrl(subtype::kCts, 200), at(256));
  TEST_ASSERT_EQUAL_UINT64(1000, b.reservedUs);
  // BlockAck（768〜1268）は 984 より後の 284µs だけ増える
  addFrame(b, ctrl(subtype::kBlockAck, 500), at(768));
  TEST_ASSERT_EQUAL_UINT64(1284, b.reservedUs);
  TEST_ASSERT_EQUAL_UINT32(1268, b.navEndUs);
}

// 受信時刻が逆順（ありえないはず）でも、二重に数えず、予約の終わりを巻き戻さない
static void test_stats_reverse_order_time() {
  DwellAccum a;
  addFrame(a, ctrl(subtype::kRts, 100), at(5000));  // 5000〜5100
  addFrame(a, ctrl(subtype::kCts, 300), at(1000));  // 1000〜1300：前の予約より前 → 数えない
  TEST_ASSERT_EQUAL_UINT64(100, a.reservedUs);
  TEST_ASSERT_EQUAL_UINT32(5100, a.navEndUs);
  addFrame(a, ctrl(subtype::kCts, 100), at(5050));  // 5050〜5150：5100 より後の 50µs
  TEST_ASSERT_EQUAL_UINT64(150, a.reservedUs);
  // 同じ時刻・同じ長さの予約は 1 回だけ
  addFrame(a, ctrl(subtype::kAck, 100), at(9000));
  addFrame(a, ctrl(subtype::kAck, 100), at(9000));
  TEST_ASSERT_EQUAL_UINT64(250, a.reservedUs);
}

// 予約として数えないもの
static void test_stats_reservation_requires_valid_control() {
  DwellAccum a;
  FrameHeader bad = ctrl(subtype::kCts, 500);
  bad.valid = false;
  addFrame(a, bad, at(100));
  FrameHeader aid = ctrl(subtype::kAck, 500);
  aid.durationValid = false;
  addFrame(a, aid, at(200));
  addFrame(a, ctrl(subtype::kPsPoll, 500), at(300));
  addFrame(a, ctrl(subtype::kBlockAckRequest, 500), at(400));
  FrameHeader d = data(0, true, false, false);
  d.durationValid = true;
  d.durationUs = 500;
  addFrame(a, d, at(500));
  TEST_ASSERT_EQUAL_UINT64(0, a.reservedUs);
  TEST_ASSERT_FALSE(a.hasNav);
  TEST_ASSERT_EQUAL_UINT32(5, a.frames);
}

static void test_stats_noise_values() {
  DwellAccum a;
  addFrame(a, FrameHeader{}, at(0, 0, 0));     // 0 は値なし
  addFrame(a, FrameHeader{}, at(0, 0, 5));     // 正の値も（ありえないが）そのまま足す
  addFrame(a, FrameHeader{}, at(0, 0, -128));  // 最小
  TEST_ASSERT_EQUAL_UINT32(2, a.noiseCount);
  TEST_ASSERT_EQUAL_INT32(-123, a.noiseSum);
  a.dwellUs = 1000;
  ChannelHistory h;
  h.push(a);
  const ChannelMetrics m = computeMetrics(h);
  TEST_ASSERT_TRUE(m.hasNoise);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -61.5f, m.noiseDbm);

  // ノイズ 0 だけなら値なし
  DwellAccum z;
  addFrame(z, FrameHeader{}, at(0, 0, 0));
  ChannelHistory hz;
  hz.push(z);
  TEST_ASSERT_FALSE(computeMetrics(hz).hasNoise);
}

static void test_stats_history_after_many_pushes() {
  ChannelHistory h;
  for (uint32_t i = 0; i < 1003; ++i) {
    DwellAccum a;
    a.frames = i;
    a.dwellUs = 1000000;
    h.push(a);
    TEST_ASSERT_TRUE(h.count <= params::kAverageRounds);
    TEST_ASSERT_TRUE(h.next < params::kAverageRounds);
  }
  TEST_ASSERT_EQUAL_UINT8(params::kAverageRounds, h.count);
  const ChannelMetrics m = computeMetrics(h);
  TEST_ASSERT_EQUAL_UINT8(params::kAverageRounds, m.rounds);
  // 直近 5 周（998〜1002）の合計 5000 フレーム ÷ 5 秒
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1000.0f, m.packetsPerSec);
  h.clear();
  TEST_ASSERT_EQUAL_UINT8(0, computeMetrics(h).rounds);
}

static void test_stats_zero_dwell_and_retry_boundary() {
  ChannelHistory h;
  DwellAccum a;
  a.frames = 10;
  a.airtimeUs = 1000;
  a.dataFrames = 19;
  a.dataRetries = 19;
  h.push(a);  // 滞在時間 0：割り算をしない
  ChannelMetrics m = computeMetrics(h);
  TEST_ASSERT_EQUAL_UINT8(1, m.rounds);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.packetsPerSec);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.utilizationPct);
  TEST_ASSERT_FALSE(m.hasRetry);  // 19 フレームでは足りない

  DwellAccum b;
  b.dataFrames = 1;
  h.push(b);  // 合計 20 フレーム
  m = computeMetrics(h);
  TEST_ASSERT_TRUE(m.hasRetry);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 95.0f, m.retryPct);
}

static void test_stats_legacy_11b_filters() {
  DwellAccum a;
  addFrame(a, data(0, true, false, false), at(0, 0, 0, true));   // 数える
  addFrame(a, data(0, true, false, false), at(0, 0, 0, false));  // 11b のレートでない
  addFrame(a, data(0, true, false, true), at(0, 0, 0, true));    // 再送
  addFrame(a, data(4, true, false, false), at(0, 0, 0, true));   // Null
  addFrame(a, data(8, true, false, false), at(0, 0, 0, true));   // QoS Data
  addFrame(a, data(0, false, true, false), at(0, 0, 0, true));   // AP → 端末
  addFrame(a, data(0, true, true, false), at(0, 0, 0, true));    // WDS
  addFrame(a, data(0, false, false, false), at(0, 0, 0, true));  // IBSS
  FrameHeader bad = data(0, true, false, false);
  bad.valid = false;
  addFrame(a, bad, at(0, 0, 0, true));  // ヘッダー不正
  TEST_ASSERT_EQUAL_UINT32(1, a.legacy11bFrames);
  TEST_ASSERT_EQUAL_UINT32(8, a.dataFrames);
}

static void test_stats_beacon_airtime_only_beacons() {
  DwellAccum a;
  FrameHeader beacon;
  beacon.valid = true;
  beacon.subtype = subtype::kBeacon;
  FrameHeader probe = beacon;
  probe.subtype = subtype::kProbeResponse;
  addFrame(a, beacon, at(0, 300));
  addFrame(a, probe, at(0, 500));
  TEST_ASSERT_EQUAL_UINT64(300, a.beaconAirtimeUs);
  TEST_ASSERT_EQUAL_UINT64(800, a.airtimeUs);
}

static void test_stats_bss_load_rounding() {
  gTable = ApTable{};
  const uint8_t utils[] = {255, 0, 128, 127, 1, 3};
  const int16_t expected[] = {100, 0, 50, 50, 0, 1};
  for (size_t i = 0; i < sizeof(utils); ++i) {
    gTable = ApTable{};
    ApInfo ap = makeAp(1, 6, -60);
    ap.hasBssLoad = true;
    ap.bssLoadUtil = utils[i];
    gTable.aps[gTable.count++] = ap;
    TEST_ASSERT_EQUAL_INT16(expected[i], channelBssLoadPct(gTable, 6));
    TEST_ASSERT_EQUAL_INT16(-1, channelBssLoadPct(gTable, 7));
  }
}

static void test_stats_mean_noise_edges() {
  float out = 123.0f;
  TEST_ASSERT_FALSE(meanNoiseDbm(nullptr, 0, out));
  ChannelMetrics m[3];
  m[0].hasNoise = true;  // rounds 0 は使わない
  m[0].noiseDbm = -10.0f;
  m[1].rounds = 1;
  m[1].hasNoise = false;
  m[1].noiseDbm = -20.0f;
  TEST_ASSERT_FALSE(meanNoiseDbm(m, 3, out));
  m[2].rounds = 1;
  m[2].hasNoise = true;
  m[2].noiseDbm = -95.0f;
  TEST_ASSERT_TRUE(meanNoiseDbm(m, 3, out));
  TEST_ASSERT_EQUAL_FLOAT(-95.0f, out);
}

// 区間の和を総当たりで求めて、addFrame の予約の合計と比べる（時刻は単調増加、一周をまたぐ）
static void test_stats_reservation_matches_interval_union() {
  uint64_t seed = 0x9E3779B97F4A7C15ull;
  const auto rnd = [&seed]() {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return static_cast<uint32_t>(seed >> 32);
  };
  for (int trial = 0; trial < 200; ++trial) {
    DwellAccum acc;
    uint64_t t = 0xFFFF0000ull + (rnd() % 0x20000);  // 一周の手前から始める
    uint64_t unionEnd = 0;
    uint64_t expected = 0;
    bool any = false;
    for (int k = 0; k < 50; ++k) {
      t += rnd() % 400;
      const uint16_t dur = static_cast<uint16_t>(rnd() % 600);
      addFrame(acc, ctrl(subtype::kCts, dur), at(static_cast<uint32_t>(t)));
      if (dur == 0) continue;
      const uint64_t start = t;
      const uint64_t end = t + dur;
      if (!any || start >= unionEnd) {
        expected += end - start;
      } else if (end > unionEnd) {
        expected += end - unionEnd;
      }
      if (!any || end > unionEnd) unionEnd = end;
      any = true;
    }
    TEST_ASSERT_EQUAL_UINT64(expected, acc.reservedUs);
  }
}

// --- scoring ---

static void test_score_full_table() {
  gTable = ApTable{};
  for (uint8_t i = 0; i < params::kMaxAps; ++i) gTable.aps[gTable.count++] = makeAp(i, 6, -40);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(100, s.score[5]);
  TEST_ASSERT_EQUAL_UINT8(64, s.apCount[5]);
  TEST_ASSERT_EQUAL_UINT8(64, s.overlapCount[5]);
  TEST_ASSERT_EQUAL_UINT8(64, s.overlapCount[2]);  // ch3（差 3）
  TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[1]);   // ch2（差 4）
  TEST_ASSERT_EQUAL_UINT8(1, s.recommended);       // 0 の ch が並ぶときは小さい方

  // 64 台を 40MHz で全 ch に散らしても、スコアは 100 を超えない
  gTable = ApTable{};
  for (uint8_t i = 0; i < params::kMaxAps; ++i) {
    const SecondChannel sc = (i % 3 == 0) ? SecondChannel::Above
                             : (i % 3 == 1) ? SecondChannel::Below
                                            : SecondChannel::None;
    gTable.aps[gTable.count++] = makeAp(i, static_cast<uint8_t>(1 + i % 13), -30, sc);
  }
  computeChannelScores(gTable, s);
  for (size_t c = 0; c < params::kChannelCount; ++c) {
    TEST_ASSERT_TRUE(s.score[c] <= 100);
    TEST_ASSERT_TRUE(s.overlapCount[c] <= 64);
  }
  TEST_ASSERT_TRUE(s.recommended >= 1 && s.recommended <= 13);
}

static void test_score_zero_strength_and_out_of_range() {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 3, -95);  // 強さ 0
  gTable.aps[gTable.count++] = makeAp(2, 9, -90);  // 強さ 0
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(1, s.recommended);  // 全 ch 同点（0）→ ch1
  TEST_ASSERT_EQUAL_UINT8(1, s.apCount[2]);
  for (size_t c = 0; c < params::kChannelCount; ++c) {
    TEST_ASSERT_EQUAL_UINT8(0, s.score[c]);
    TEST_ASSERT_EQUAL_UINT8(0, s.overlapCount[c]);  // 強さ 0 の AP は「重なる AP」に数えない
  }

  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 0, -40);
  gTable.aps[gTable.count++] = makeAp(2, 14, -40);
  gTable.aps[gTable.count++] = makeAp(3, 200, -40);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(0, s.recommended);  // 範囲内の AP が無い
  for (size_t c = 0; c < params::kChannelCount; ++c) {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s.raw[c]);
    TEST_ASSERT_EQUAL_UINT8(0, s.apCount[c]);
  }
}

static void test_score_strength_extremes_and_rounding() {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, apStrength(-128));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, apStrength(-90));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.025f, apStrength(-89));
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.5f, apStrength(-70));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, apStrength(-50));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, apStrength(127));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, overlapWeight(4));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, overlapWeight(-100));
  TEST_ASSERT_EQUAL_FLOAT(0.75f, overlapWeight(-1));

  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 6, -50);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(33, s.score[5]);  // 1/3
  TEST_ASSERT_EQUAL_UINT8(25, s.score[6]);  // 0.75/3
  gTable.aps[gTable.count++] = makeAp(2, 6, -50);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(67, s.score[5]);  // 2/3
  TEST_ASSERT_EQUAL_UINT8(50, s.score[6]);  // 1.5/3
  gTable.aps[gTable.count++] = makeAp(3, 6, -50);
  computeChannelScores(gTable, s);
  TEST_ASSERT_EQUAL_UINT8(100, s.score[5]);
}

static void test_score_40mhz_edges() {
  // ch2 Below（セカンダリ -2）：ch1 は primary（差 1）と secondary（差 3）の両方から。台数は 1
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 2, -50, SecondChannel::Below);
  ChannelScores s;
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, s.raw[0]);
  TEST_ASSERT_EQUAL_UINT8(1, s.overlapCount[0]);
  // ch13 Above（セカンダリ 17）：範囲内には効かない
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 13, -50, SecondChannel::Above);
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, s.raw[12]);
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.25f, s.raw[9]);
  // ch1 Below（セカンダリ -3）：範囲内には効かない
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 1, -50, SecondChannel::Below);
  computeChannelScores(gTable, s);
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 1.0f, s.raw[0]);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, s.raw[4]);
}

// --- report ---

static void test_report_all_channels_tied() {
  const uint8_t zero[13] = {};
  Report r;
  computeReport(scoresOf(zero), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(1, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);

  // 全 ch 60：推奨は ch1。推奨と同じスコアの ch は避ける ch にしない
  uint8_t sixty[13];
  std::memset(sixty, 60, sizeof(sixty));
  computeReport(scoresOf(sixty), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);

  // 推奨より高い ch どうしが同点：小さい ch から
  const uint8_t tied[13] = {60, 80, 80, 60, 80, 60, 60, 80, 60, 60, 60, 60, 60};
  computeReport(scoresOf(tied), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(3, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT8(2, r.avoid[0]);
  TEST_ASSERT_EQUAL_UINT8(3, r.avoid[1]);
  TEST_ASSERT_EQUAL_UINT8(5, r.avoid[2]);

  // 1・6・11 を優先して推奨が最小でないとき：推奨より高い ch だけ（最小の ch3 は入らない）
  const uint8_t pref[13] = {60, 70, 52, 70, 70, 70, 70, 70, 70, 70, 70, 70, 70};
  computeReport(scoresOf(pref), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(3, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT8(2, r.avoid[0]);
  TEST_ASSERT_EQUAL_UINT8(4, r.avoid[1]);
  TEST_ASSERT_EQUAL_UINT8(5, r.avoid[2]);
}

static void test_report_prefer_margin_exact() {
  Report r;
  // 最小は ch3（5）、1・6・11 の最小は ch1（15）：差 10 → ch1
  const uint8_t gap10[13] = {15, 50, 5, 50, 50, 20, 50, 50, 50, 50, 20, 50, 50};
  computeReport(scoresOf(gap10), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  // 差 11 → ch3 のまま
  const uint8_t gap11[13] = {16, 50, 5, 50, 50, 20, 50, 50, 50, 50, 20, 50, 50};
  computeReport(scoresOf(gap11), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.recommended);
  TEST_ASSERT_FALSE(preferredOverLowest(r));
  // 1・6・11 どうしが同点なら小さい方
  const uint8_t tie[13] = {15, 50, 5, 50, 50, 15, 50, 50, 50, 50, 15, 50, 50};
  computeReport(scoresOf(tie), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(1, r.recommended);
  // 1・6・11 の中で ch6 が一番低い
  const uint8_t six[13] = {20, 50, 5, 50, 50, 14, 50, 50, 50, 50, 15, 50, 50};
  computeReport(scoresOf(six), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(6, r.recommended);
  // 最小が 1・6・11 以外の ch と ch6 で同点：最小は小さい ch（3）、推奨は ch6
  const uint8_t same[13] = {20, 50, 10, 50, 50, 10, 50, 50, 50, 50, 15, 50, 50};
  computeReport(scoresOf(same), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(3, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(6, r.recommended);
}

static void test_report_avoid_exact_50() {
  Report r;
  const uint8_t s[13] = {0, 0, 0, 0, 50, 0, 49, 0, 0, 0, 0, 0, 0};
  computeReport(scoresOf(s), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(1, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT8(5, r.avoid[0]);

  // 全 ch が 50 以上：推奨の ch は避ける ch に入れない。高い順
  const uint8_t busy[13] = {70, 80, 90, 85, 50, 75, 60, 55, 95, 65, 72, 52, 51};
  computeReport(scoresOf(busy), nullptr, tableOnChannel(7), r);
  TEST_ASSERT_EQUAL_UINT8(5, r.lowestChannel);
  TEST_ASSERT_EQUAL_UINT8(5, r.recommended);  // ch1（70）とは差 20
  TEST_ASSERT_EQUAL_UINT8(3, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT8(9, r.avoid[0]);
  TEST_ASSERT_EQUAL_UINT8(3, r.avoid[1]);
  TEST_ASSERT_EQUAL_UINT8(4, r.avoid[2]);
  for (uint8_t k = 0; k < r.avoidCount; ++k) TEST_ASSERT_NOT_EQUAL(r.recommended, r.avoid[k]);
}

static void test_report_missing_value_combinations() {
  const uint8_t s[13] = {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50};
  ChannelMetrics m[13];
  // ch1：巡回前（rounds 0）→ 混雑スコアだけ
  // ch2：利用率だけ → (0.4×50 + 0.4×20) / 0.8 = 35
  m[1].rounds = 1;
  m[1].utilizationPct = 20.0f;
  // ch3：全部 → 0.4×50 + 0.4×20 + 0.2×100 = 48
  m[2].rounds = 1;
  m[2].utilizationPct = 20.0f;
  m[2].hasRetry = true;
  m[2].retryPct = 100.0f;
  // ch4：ノイズだけ（rounds 0）→ 平均に入れない
  m[3].hasNoise = true;
  m[3].noiseDbm = -10.0f;
  // ch5：ノイズあり（1ch だけなので差 0）
  m[4].rounds = 1;
  m[4].hasNoise = true;
  m[4].noiseDbm = -90.0f;
  Report r;
  computeReport(scoresOf(s), m, tableOnChannel(7), r);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(50, r.channels[0].score);
  TEST_ASSERT_FALSE(r.channels[0].hasUtil);
  TEST_ASSERT_EQUAL_UINT8(35, r.channels[1].score);
  TEST_ASSERT_FALSE(r.channels[1].hasRetry);
  TEST_ASSERT_EQUAL_UINT8(48, r.channels[2].score);
  TEST_ASSERT_FALSE(r.channels[3].hasNoise);
  TEST_ASSERT_TRUE(r.channels[4].hasNoise);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.channels[4].noiseDiffDb);

  // AP が無くても計測値があれば判定する
  gTable = ApTable{};
  const uint8_t zero[13] = {};
  ChannelMetrics only[13];
  for (auto& x : only) {
    x.rounds = 1;
    x.utilizationPct = 50.0f;
  }
  only[8].utilizationPct = 1.0f;
  computeReport(scoresOf(zero), only, gTable, r);
  TEST_ASSERT_TRUE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(9, r.lowestChannel);

  // AP も計測値も無い → 無効
  ChannelMetrics none[13];
  computeReport(scoresOf(zero), none, gTable, r);
  TEST_ASSERT_FALSE(r.valid);
  TEST_ASSERT_EQUAL_UINT8(0, r.recommended);
  TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);
  TEST_ASSERT_EQUAL_UINT16(0, r.warnings);
  computeReport(scoresOf(zero), nullptr, gTable, r);
  TEST_ASSERT_FALSE(r.valid);
  // 範囲外の ch の AP だけ → 無効
  computeReport(scoresOf(zero), nullptr, tableOnChannel(14), r);
  TEST_ASSERT_FALSE(r.valid);

  // スキャン方式でも 11b にしか対応しない AP は警告する
  gTable = ApTable{};
  ApInfo b = makeAp(1, 3, -60);
  b.phyB = true;
  gTable.aps[gTable.count++] = b;
  computeReport(scoresOf(zero), nullptr, gTable, r);
  TEST_ASSERT_TRUE((r.channels[2].reasons & kReasonLegacy11b) != 0);
  TEST_ASSERT_TRUE((r.warnings & kReasonLegacy11b) != 0);
}

static void test_report_reason_thresholds() {
  uint8_t s[13] = {};
  s[0] = 50;  // ch1：強い AP が多い
  s[1] = 49;
  ChannelMetrics m[13];
  for (auto& x : m) x.rounds = 1;
  m[2].utilizationPct = 30.0f;  // ちょうど 30 は「高い」ではない
  m[3].utilizationPct = 30.1f;
  m[4].hasRetry = true;
  m[4].retryPct = 10.0f;
  m[5].hasRetry = true;
  m[5].retryPct = 10.1f;
  m[6].legacy11bFrames = 2;
  m[7].legacy11bFrames = 3;
  m[8].beaconAirtimePct = 9.99f;
  m[9].beaconAirtimePct = 10.0f;
  // ノイズ：平均 -90 に対して ch11 は +5（ちょうど）、ch12 は -5
  m[10].hasNoise = true;
  m[10].noiseDbm = -85.0f;
  m[11].hasNoise = true;
  m[11].noiseDbm = -95.0f;
  Report r;
  computeReport(scoresOf(s), m, tableOnChannel(7), r);
  const auto has = [&r](size_t i, uint16_t bit) { return (r.channels[i].reasons & bit) != 0; };
  TEST_ASSERT_TRUE(has(0, kReasonStrongAps));
  TEST_ASSERT_FALSE(has(1, kReasonStrongAps));
  TEST_ASSERT_FALSE(has(2, kReasonHighUtil));
  TEST_ASSERT_TRUE(has(3, kReasonHighUtil));
  TEST_ASSERT_FALSE(has(4, kReasonHighRetry));
  TEST_ASSERT_TRUE(has(5, kReasonHighRetry));
  TEST_ASSERT_FALSE(has(6, kReasonLegacy11b));
  TEST_ASSERT_TRUE(has(7, kReasonLegacy11b));
  TEST_ASSERT_FALSE(has(8, kReasonBeaconHeavy));
  TEST_ASSERT_TRUE(has(9, kReasonBeaconHeavy));
  TEST_ASSERT_TRUE(has(10, kReasonHighNoise));
  TEST_ASSERT_FALSE(has(11, kReasonHighNoise));
  // 警告に入るのはノイズ・11b・ビーコンだけ
  TEST_ASSERT_EQUAL_UINT16(kReasonHighNoise | kReasonLegacy11b | kReasonBeaconHeavy, r.warnings);
}

static void test_report_score_clamped() {
  uint8_t s[13];
  std::memset(s, 100, sizeof(s));
  ChannelMetrics m[13];
  for (auto& x : m) {
    x.rounds = 1;
    x.utilizationPct = 100.0f;
    x.reservedPct = 100.0f;
    x.hasRetry = true;
    x.retryPct = 100.0f;
  }
  Report r;
  computeReport(scoresOf(s), m, tableOnChannel(7), r);
  for (const ChannelJudgement& j : r.channels) TEST_ASSERT_EQUAL_UINT8(100, j.score);
}

// --- stations ---

static void test_sta_full_table_updates_existing() {
  gStations = StationTable{};
  for (uint16_t i = 0; i < params::kMaxStations; ++i) {
    noteStation(gStations, sta(i).b, bss(1).b, 10 + i);
  }
  TEST_ASSERT_EQUAL_UINT16(params::kMaxStations, gStations.count);
  // 既にいる端末なら入れ替えずに更新する（最も古い端末は残る）
  noteStation(gStations, sta(50).b, bss(2).b, 500);
  TEST_ASSERT_EQUAL_UINT16(params::kMaxStations, gStations.count);
  TEST_ASSERT_EQUAL_UINT16(1, countStations(gStations, bss(2).b));
  TEST_ASSERT_EQUAL_UINT8(0, gStations.entries[0].mac[5]);
  // 新しい端末は最も古い（round 10）の端末と入れ替わる
  noteStation(gStations, sta(999).b, bss(2).b, 501);
  TEST_ASSERT_EQUAL_UINT16(params::kMaxStations, gStations.count);
  TEST_ASSERT_EQUAL_UINT8(sta(999).b[5], gStations.entries[0].mac[5]);
  TEST_ASSERT_EQUAL_UINT16(2, countStations(gStations, bss(2).b));
}

static void test_sta_group_addresses() {
  gStations = StationTable{};
  const uint8_t ipv6[6] = {0x33, 0x33, 0x00, 0x00, 0x00, 0x01};
  const uint8_t stp[6] = {0x01, 0x80, 0xC2, 0x00, 0x00, 0x00};
  const uint8_t localGroup[6] = {0x03, 0x00, 0x00, 0x00, 0x00, 0x01};
  noteStation(gStations, ipv6, bss(1).b, 1);
  noteStation(gStations, stp, bss(1).b, 1);
  noteStation(gStations, localGroup, bss(1).b, 1);
  TEST_ASSERT_EQUAL_UINT16(0, gStations.count);
  noteStation(gStations, sta(1).b, bss(1).b, 1);  // ローカル管理のユニキャストは数える
  TEST_ASSERT_EQUAL_UINT16(1, gStations.count);
}

static void test_sta_round_wrap_expire() {
  gStations = StationTable{};
  noteStation(gStations, sta(1).b, bss(1).b, 0xFFFFFFFEu);
  noteStation(gStations, sta(2).b, bss(1).b, 0xFFFFFFFFu);
  noteStation(gStations, sta(3).b, bss(1).b, 0);
  expireStations(gStations, 1);  // 3 周前・2 周前・1 周前
  TEST_ASSERT_EQUAL_UINT16(2, gStations.count);
  TEST_ASSERT_EQUAL_UINT8(2, gStations.entries[0].mac[5]);
  TEST_ASSERT_EQUAL_UINT8(3, gStations.entries[1].mac[5]);
}

// 周回の番号が一周したあとも、満杯のときは最も長く見えていない端末と入れ替える
static void test_sta_round_wrap_replace() {
  gStations = StationTable{};
  for (uint16_t i = 0; i < params::kMaxStations; ++i) {
    uint32_t round = 0xFFFFFFF0u;
    if (i == 7) round = 0xFFFFFFE0u;  // 最も古い
    if (i == 9) round = 2;            // 一周したあと（最も新しい）
    noteStation(gStations, sta(i).b, bss(1).b, round);
  }
  noteStation(gStations, sta(999).b, bss(1).b, 3);
  TEST_ASSERT_EQUAL_UINT8(sta(999).b[5], gStations.entries[7].mac[5]);
  TEST_ASSERT_EQUAL_UINT8(9, gStations.entries[9].mac[5]);
}

static void test_sta_null_addresses() {
  gStations = StationTable{};
  noteStation(gStations, nullptr, bss(1).b, 1);
  noteStation(gStations, sta(1).b, nullptr, 1);
  TEST_ASSERT_EQUAL_UINT16(0, gStations.count);
  TEST_ASSERT_EQUAL_UINT16(0, countStations(gStations, nullptr));
}

// --- ap_traffic ---

static void test_traffic_null_and_odd_frames() {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 6, -50);
  gStations = StationTable{};
  const uint8_t* ap = gTable.aps[0].bssid;
  const Mac s1 = sta(1);

  FrameHeader h = data(0, true, false, false);
  h.addr1 = nullptr;  // ありえないが、落ちない
  h.addr2 = s1.b;
  accountDataFrame(gTable, gStations, h, 100, 6, 1);
  h.addr1 = ap;
  h.addr2 = nullptr;
  accountDataFrame(gTable, gStations, h, 100, 6, 1);
  // IBSS（ToDS・FromDS どちらも無し）
  FrameHeader ibss = data(0, false, false, false);
  ibss.addr1 = ap;
  ibss.addr2 = s1.b;
  accountDataFrame(gTable, gStations, ibss, 100, 6, 1);
  // 管理フレーム
  FrameHeader mgmt;
  mgmt.valid = true;
  mgmt.addr1 = ap;
  mgmt.addr2 = s1.b;
  accountDataFrame(gTable, gStations, mgmt, 100, 6, 1);
  // 端末が AP 自身（BSSID と同じ）：通信量には数えるが端末にはしない
  FrameHeader self = data(0, true, false, false);
  self.addr1 = ap;
  self.addr2 = ap;
  accountDataFrame(gTable, gStations, self, 100, 6, 1);

  TEST_ASSERT_EQUAL_UINT16(0, gStations.count);
  TEST_ASSERT_EQUAL_UINT32(1, gTable.aps[0].traffic.dwellFrames);
}

static void test_traffic_zero_dwell_and_retry_boundary() {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 6, -50);
  gTable.aps[0].traffic.dwellFrames = 5;
  finishApDwell(gTable, 6, 0);  // 滞在 0µs は平均に入れない
  TEST_ASSERT_FALSE(gTable.aps[0].traffic.measured);

  ApTraffic t;
  t.measured = true;
  t.framesPerDwell = 4.0f;  // 5 周で 20 フレーム：ちょうど足りる
  t.retriesPerDwell = 1.0f;
  float pct = 0.0f;
  TEST_ASSERT_TRUE(apRetryPct(t, pct));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, pct);
  t.framesPerDwell = 3.9f;
  TEST_ASSERT_FALSE(apRetryPct(t, pct));
  t.framesPerDwell = 0.0f;
  t.measured = true;
  TEST_ASSERT_FALSE(apRetryPct(t, pct));  // 0 で割らない
}

static void test_traffic_round_wrap() {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 6, -50);
  gStations = StationTable{};
  FrameHeader h = data(0, true, false, false);
  h.addr1 = gTable.aps[0].bssid;
  const Mac s1 = sta(1);
  h.addr2 = s1.b;
  accountDataFrame(gTable, gStations, h, 100, 6, 0xFFFFFFFFu);
  expireStations(gStations, 1);  // 2 周前：残す
  updateStationCounts(gTable, gStations);
  TEST_ASSERT_EQUAL_UINT8(1, gTable.aps[0].traffic.stations);
  expireStations(gStations, 2);  // 3 周前：消す
  updateStationCounts(gTable, gStations);
  TEST_ASSERT_EQUAL_UINT8(0, gTable.aps[0].traffic.stations);
}

// --- ap_table（周回の番号の一周） ---

static void test_ap_table_round_wrap_replace() {
  gTable = ApTable{};
  for (uint8_t i = 0; i < params::kMaxAps; ++i) {
    ApInfo ap = makeAp(i, 6, -60);
    uint32_t round = 0xFFFFFFF0u;
    if (i == 7) round = 0xFFFFFFE0u;  // 最も古い
    if (i == 9) round = 2;            // 一周したあと（最も新しい）
    gTable.aps[gTable.count] = ap;
    gTable.aps[gTable.count++].lastSeenScan = round;
  }
  upsertAp(gTable, makeAp(200, 1, -80), 3);
  TEST_ASSERT_EQUAL_UINT8(200, gTable.aps[7].bssid[5]);
  TEST_ASSERT_EQUAL_UINT8(9, gTable.aps[9].bssid[5]);
}

// --- history ---

static void test_history_after_wrap() {
  static WaterfallHistory h;
  h = WaterfallHistory{};
  TEST_ASSERT_NULL(h.utilAt(0));
  TEST_ASSERT_NULL(h.scoreAt(0));
  const size_t total = 250;
  for (size_t i = 0; i < total; ++i) {
    Report r;
    for (auto& j : r.channels) {
      j.score = static_cast<uint8_t>(i % 100);
      j.hasUtil = true;
      j.utilPct = static_cast<float>((i + 1) % 100);
    }
    h.push(r);
  }
  TEST_ASSERT_EQUAL_UINT16(params::kWaterfallRows, h.count);
  TEST_ASSERT_EQUAL_UINT16(total % params::kWaterfallRows, h.next);
  for (size_t age = 0; age < params::kWaterfallRows; ++age) {
    const size_t row = total - 1 - age;
    TEST_ASSERT_EQUAL_UINT8(row % 100, h.scoreAt(age)[12]);
    TEST_ASSERT_EQUAL_UINT8((row + 1) % 100, h.utilAt(age)[0]);
  }
  TEST_ASSERT_NULL(h.utilAt(params::kWaterfallRows));
  TEST_ASSERT_NULL(h.scoreAt(params::kWaterfallRows));
  TEST_ASSERT_NULL(h.utilAt(SIZE_MAX));
  TEST_ASSERT_NULL(h.scoreAt(SIZE_MAX));
}

static void test_history_util_rounding() {
  static WaterfallHistory h;
  h = WaterfallHistory{};
  Report r;
  const float utils[] = {99.5f, 0.49f, -5.0f, 100.4f, 50.5f, 1e9f};
  const uint8_t expected[] = {100, 0, 0, 100, 51, 100};
  for (size_t i = 0; i < 6; ++i) {
    r.channels[i].hasUtil = true;
    r.channels[i].utilPct = utils[i];
  }
  r.channels[6].hasUtil = false;
  r.channels[6].utilPct = 80.0f;  // 未計測なら 0
  h.push(r);
  for (size_t i = 0; i < 6; ++i) TEST_ASSERT_EQUAL_UINT8(expected[i], h.utilAt(0)[i]);
  TEST_ASSERT_EQUAL_UINT8(0, h.utilAt(0)[6]);
}

void runHardeningLogicTests() {
  RUN_TEST(test_stats_reservation_wrap_variants);
  RUN_TEST(test_stats_reverse_order_time);
  RUN_TEST(test_stats_reservation_requires_valid_control);
  RUN_TEST(test_stats_noise_values);
  RUN_TEST(test_stats_history_after_many_pushes);
  RUN_TEST(test_stats_zero_dwell_and_retry_boundary);
  RUN_TEST(test_stats_legacy_11b_filters);
  RUN_TEST(test_stats_beacon_airtime_only_beacons);
  RUN_TEST(test_stats_bss_load_rounding);
  RUN_TEST(test_stats_mean_noise_edges);
  RUN_TEST(test_stats_reservation_matches_interval_union);
  RUN_TEST(test_score_full_table);
  RUN_TEST(test_score_zero_strength_and_out_of_range);
  RUN_TEST(test_score_strength_extremes_and_rounding);
  RUN_TEST(test_score_40mhz_edges);
  RUN_TEST(test_report_all_channels_tied);
  RUN_TEST(test_report_prefer_margin_exact);
  RUN_TEST(test_report_avoid_exact_50);
  RUN_TEST(test_report_missing_value_combinations);
  RUN_TEST(test_report_reason_thresholds);
  RUN_TEST(test_report_score_clamped);
  RUN_TEST(test_sta_full_table_updates_existing);
  RUN_TEST(test_sta_group_addresses);
  RUN_TEST(test_sta_round_wrap_expire);
  RUN_TEST(test_sta_round_wrap_replace);
  RUN_TEST(test_sta_null_addresses);
  RUN_TEST(test_traffic_null_and_odd_frames);
  RUN_TEST(test_traffic_zero_dwell_and_retry_boundary);
  RUN_TEST(test_traffic_round_wrap);
  RUN_TEST(test_ap_table_round_wrap_replace);
  RUN_TEST(test_history_after_wrap);
  RUN_TEST(test_history_util_rounding);
}
