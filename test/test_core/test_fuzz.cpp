// 乱数のバイト列を解析関数に大量に入れて、範囲外を読まないか・結果が矛盾しないかを確かめる。
// バッファは毎回ちょうどの長さで確保するので、AddressSanitizer を付けると 1 バイトの読みすぎも見つかる
// （platformio.ini の env:native-asan）。乱数の種は固定（失敗を再現できるように）。
#include <unity.h>

#include <cstdint>
#include <cstring>
#include <memory>

#include "core/ap_info.h"
#include "core/frame_parser.h"
#include "core/ie_parser.h"
#include "core/report.h"
#include "core/scoring.h"
#include "core/stats.h"

using namespace airscope;

namespace {

struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed) : s(seed) {}
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return static_cast<uint32_t>(s >> 32);
  }
  uint32_t below(uint32_t n) { return n == 0 ? 0 : next() % n; }
  uint8_t byte() { return static_cast<uint8_t>(next()); }
};

// 解析が意味を持ちやすい Frame Control の 1 バイト目
constexpr uint8_t kInterestingFc0[] = {
    0x80, 0x50, 0x40, 0x08, 0x48, 0x88, 0xC8, 0xD4, 0xC4, 0xB4, 0x94, 0x84, 0xA4, 0xE4, 0xF4,
    0x74, 0x0C, 0xFC, 0x81, 0x00,
};
// IE の番号（解析するものと、しないもの）
constexpr uint8_t kInterestingIe[] = {0, 1, 3, 5, 7, 11, 42, 45, 48, 50, 61, 127, 221, 255, 114, 2};

// 長さ len ちょうどの領域（len が 0 でも 0 バイトの領域を確保する）
std::unique_ptr<uint8_t[]> exactBuffer(size_t len) { return std::unique_ptr<uint8_t[]>(new uint8_t[len]); }

void checkHeader(const FrameHeader& h, const uint8_t* buf, size_t len) {
  if (!h.valid) return;
  TEST_ASSERT_TRUE(h.headerLength >= 10);
  TEST_ASSERT_TRUE(h.headerLength <= len);
  TEST_ASSERT_TRUE(h.type != FrameType::Extension);
  TEST_ASSERT_EQUAL_PTR(buf + 4, h.addr1);
  if (h.addr2 != nullptr) TEST_ASSERT_TRUE(h.addr2 + 6 <= buf + h.headerLength);
  if (h.addr3 != nullptr) TEST_ASSERT_TRUE(h.addr3 + 6 <= buf + h.headerLength);
  if (!h.durationValid) TEST_ASSERT_EQUAL_UINT16(0, h.durationUs);
}

}  // namespace

static void test_fuzz_parse_frame_header() {
  Rng rng(0xA1B2C3D4E5F60718ull);
  for (int iter = 0; iter < 200000; ++iter) {
    const size_t len = rng.below(48);
    auto buf = exactBuffer(len);
    for (size_t i = 0; i < len; ++i) buf[i] = rng.byte();
    if (len > 0 && rng.below(2) == 0) buf[0] = kInterestingFc0[rng.below(sizeof(kInterestingFc0))];
    const FrameHeader h = parseFrameHeader(buf.get(), len);
    checkHeader(h, buf.get(), len);
    (void)isReservationFrame(h);
    (void)isPlainData(h);
  }
}

// 完全にでたらめなバイト列
static void test_fuzz_parse_beacon_random() {
  Rng rng(0x0123456789ABCDEFull);
  for (int iter = 0; iter < 100000; ++iter) {
    const size_t len = rng.below(params::kBeaconCopyBytes + 1);
    auto buf = exactBuffer(len);
    for (size_t i = 0; i < len; ++i) buf[i] = rng.byte();
    if (len > 0 && rng.below(4) != 0) buf[0] = rng.below(2) == 0 ? 0x80 : 0x50;
    ApInfo ap;
    if (parseBeacon(buf.get(), len, ap)) {
      TEST_ASSERT_TRUE(std::strlen(ap.ssid) <= 32);
      TEST_ASSERT_TRUE(ap.second == SecondChannel::None || ap.second == SecondChannel::Above ||
                       ap.second == SecondChannel::Below);
    }
    const bool anonymized = anonymizeBeacon(buf.get(), len, 1);
    TEST_ASSERT_EQUAL(parseFrameHeader(buf.get(), len).valid && anonymized, anonymized);
  }
}

// 正しいビーコンのヘッダーの後ろに、番号はそれらしく、長さは時々嘘の IE を並べる
static void test_fuzz_parse_beacon_structured() {
  Rng rng(0xFEEDFACECAFEBEEFull);
  uint8_t work[params::kBeaconCopyBytes];
  for (int iter = 0; iter < 100000; ++iter) {
    size_t n = 0;
    work[n++] = rng.below(2) == 0 ? 0x80 : 0x50;
    work[n++] = rng.below(4) == 0 ? 0x80 : 0x00;  // 時々 +HTC
    while (n < 24 + 12 + (work[1] ? 4u : 0u)) work[n++] = rng.byte();
    while (n + 2 <= sizeof(work) && rng.below(12) != 0) {
      const uint8_t id = kInterestingIe[rng.below(sizeof(kInterestingIe))];
      uint8_t ieLen = static_cast<uint8_t>(rng.below(rng.below(4) == 0 ? 256 : 24));
      work[n++] = id;
      work[n++] = ieLen;
      // 長さを守るか（たいていは守る）。守らないときは足りないまま終わる
      const size_t body = rng.below(8) == 0 ? rng.below(ieLen + 1u) : ieLen;
      for (size_t i = 0; i < body && n < sizeof(work); ++i) {
        // 先頭は拡張 IE の番号・OUI などに当たりやすくする
        work[n++] = (i == 0 && id == 255) ? static_cast<uint8_t>(35 + rng.below(2)) : rng.byte();
      }
      if (body < ieLen) break;
    }
    auto buf = exactBuffer(n);
    std::memcpy(buf.get(), work, n);
    ApInfo ap;
    TEST_ASSERT_TRUE(parseBeacon(buf.get(), n, ap));
    TEST_ASSERT_TRUE(std::strlen(ap.ssid) <= 32);
    TEST_ASSERT_TRUE(anonymizeBeacon(buf.get(), n, 2));
    ApInfo again;
    TEST_ASSERT_TRUE(parseBeacon(buf.get(), n, again));  // 匿名化しても解析できる
    TEST_ASSERT_EQUAL_UINT8(ap.channel, again.channel);
    TEST_ASSERT_EQUAL(static_cast<int>(ap.second), static_cast<int>(again.second));
    TEST_ASSERT_EQUAL_UINT8(ap.bssLoadUtil, again.bssLoadUtil);
    TEST_ASSERT_EQUAL(ap.phyN, again.phyN);
    TEST_ASSERT_EQUAL(ap.phyAx, again.phyAx);
  }
}

// でたらめな AP 表と計測値で、混雑スコアと総合判定が矛盾しないか
static void test_fuzz_scores_and_report() {
  Rng rng(0x5EED5EED5EED5EEDull);
  static ApTable table;
  for (int iter = 0; iter < 5000; ++iter) {
    table = ApTable{};
    table.count = static_cast<uint8_t>(rng.below(params::kMaxAps + 1));
    for (uint8_t i = 0; i < table.count; ++i) {
      ApInfo& ap = table.aps[i];
      ap = ApInfo{};
      ap.bssid[5] = i;
      ap.channel = static_cast<uint8_t>(rng.below(16));
      ap.rssi = static_cast<int8_t>(rng.byte());
      ap.second = static_cast<SecondChannel>(rng.below(3));
      ap.phyB = rng.below(2) == 0;
      ap.phyG = rng.below(2) == 0;
    }
    ChannelMetrics metrics[params::kChannelCount];
    const bool scan = rng.below(4) == 0;
    for (ChannelMetrics& m : metrics) {
      m.rounds = static_cast<uint8_t>(rng.below(params::kAverageRounds + 1));
      m.utilizationPct = static_cast<float>(rng.below(1001)) / 10.0f;
      m.reservedPct = static_cast<float>(rng.below(1001)) / 10.0f;
      m.hasRetry = rng.below(2) == 0;
      m.retryPct = static_cast<float>(rng.below(1001)) / 10.0f;
      m.hasNoise = rng.below(2) == 0;
      m.noiseDbm = -100.0f + static_cast<float>(rng.below(40));
      m.legacy11bFrames = rng.below(6);
      m.beaconAirtimePct = static_cast<float>(rng.below(300)) / 10.0f;
    }
    ChannelScores scores;
    computeChannelScores(table, scores);
    Report r;
    computeReport(scores, scan ? nullptr : metrics, table, r);

    for (size_t c = 0; c < params::kChannelCount; ++c) {
      TEST_ASSERT_TRUE(scores.score[c] <= 100);
      TEST_ASSERT_TRUE(r.channels[c].score <= 100);
      TEST_ASSERT_TRUE(scores.raw[c] >= 0.0f);
    }
    if (scores.recommended != 0) {
      TEST_ASSERT_TRUE(scores.recommended >= 1 && scores.recommended <= 13);
    }
    if (!r.valid) {
      TEST_ASSERT_EQUAL_UINT8(0, r.recommended);
      TEST_ASSERT_EQUAL_UINT8(0, r.avoidCount);
      continue;
    }
    TEST_ASSERT_TRUE(r.recommended >= 1 && r.recommended <= 13);
    const uint8_t recScore = r.channels[r.recommended - 1].score;
    const uint8_t lowScore = r.channels[r.lowestChannel - 1].score;
    TEST_ASSERT_TRUE(lowScore <= recScore);
    TEST_ASSERT_TRUE(recScore - lowScore <= params::kPreferMarginScore);
    for (size_t c = 0; c < params::kChannelCount; ++c) TEST_ASSERT_TRUE(lowScore <= r.channels[c].score);
    TEST_ASSERT_TRUE(r.avoidCount <= params::kMaxAvoidChannels);
    for (uint8_t k = 0; k < r.avoidCount; ++k) {
      const uint8_t ch = r.avoid[k];
      TEST_ASSERT_TRUE(ch >= 1 && ch <= 13);
      TEST_ASSERT_NOT_EQUAL(r.recommended, ch);
      TEST_ASSERT_TRUE(r.channels[ch - 1].score >= params::kAvoidMinScore);
      if (k > 0) TEST_ASSERT_TRUE(r.channels[r.avoid[k - 1] - 1].score >= r.channels[ch - 1].score);
      for (uint8_t j = 0; j < k; ++j) TEST_ASSERT_NOT_EQUAL(r.avoid[j], ch);
    }
    uint16_t warnings = 0;
    for (const ChannelJudgement& j : r.channels) warnings |= j.reasons & kWarningMask;
    TEST_ASSERT_EQUAL_UINT16(warnings, r.warnings);
  }
}

void runFuzzTests() {
  RUN_TEST(test_fuzz_parse_frame_header);
  RUN_TEST(test_fuzz_parse_beacon_random);
  RUN_TEST(test_fuzz_parse_beacon_structured);
  RUN_TEST(test_fuzz_scores_and_report);
}
