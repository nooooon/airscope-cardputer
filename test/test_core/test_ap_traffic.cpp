#include <unity.h>

#include "core/ap_table.h"
#include "core/ap_traffic.h"
#include "test_helpers.h"

using namespace airscope;

namespace {
const uint8_t kSta1[6] = {0x02, 0x00, 0x00, 0x00, 0x01, 0x01};
const uint8_t kSta2[6] = {0x02, 0x00, 0x00, 0x00, 0x01, 0x02};
const uint8_t kMulticast[6] = {0x01, 0x00, 0x5E, 0x00, 0x00, 0x01};

ApTable gTable;
StationTable gStations;

FrameHeader dataFrame(const uint8_t* a1, const uint8_t* a2, bool toDs, bool fromDs, bool retry) {
  FrameHeader h;
  h.valid = true;
  h.type = FrameType::Data;
  h.toDs = toDs;
  h.fromDs = fromDs;
  h.retry = retry;
  h.addr1 = a1;
  h.addr2 = a2;
  h.addr3 = a1;
  return h;
}

void reset() {
  gTable = ApTable{};
  gTable.aps[gTable.count++] = makeAp(1, 6, -50);
  gTable.aps[gTable.count++] = makeAp(2, 11, -60);
  gStations = StationTable{};
}
}  // namespace

static void test_direction_and_channel() {
  reset();
  const uint8_t* ap1 = gTable.aps[0].bssid;
  // 端末 → AP（ToDS）：addr1 が BSSID
  accountDataFrame(gTable, gStations, dataFrame(ap1, kSta1, true, false, false), 1000, 6, 1);
  // AP → 端末（FromDS）：addr2 が BSSID。再送
  accountDataFrame(gTable, gStations, dataFrame(kSta2, ap1, false, true, true), 500, 6, 1);
  // AP → マルチキャスト：通信量には数えるが端末には数えない
  accountDataFrame(gTable, gStations, dataFrame(kMulticast, ap1, false, true, false), 100, 6, 1);
  // 隣の ch に滞在中：端末は記録するが通信量は数えない
  accountDataFrame(gTable, gStations, dataFrame(ap1, kSta1, true, false, false), 9999, 5, 1);
  // WDS（ToDS と FromDS の両方）は数えない
  accountDataFrame(gTable, gStations, dataFrame(ap1, kSta1, true, true, false), 9999, 6, 1);

  const ApTraffic& t = gTable.aps[0].traffic;
  TEST_ASSERT_EQUAL_UINT32(1600, t.dwellBytes);
  TEST_ASSERT_EQUAL_UINT32(3, t.dwellFrames);
  TEST_ASSERT_EQUAL_UINT32(1, t.dwellRetries);
  updateStationCounts(gTable, gStations);
  TEST_ASSERT_EQUAL_UINT8(2, gTable.aps[0].traffic.stations);
  TEST_ASSERT_EQUAL_UINT8(0, gTable.aps[1].traffic.stations);
}

static void test_unknown_ap_ignored() {
  reset();
  const uint8_t unknown[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x77};
  accountDataFrame(gTable, gStations, dataFrame(unknown, kSta1, true, false, false), 100, 6, 1);
  TEST_ASSERT_EQUAL_UINT16(0, gStations.count);
}

static void test_moving_average() {
  reset();
  ApTraffic& t = gTable.aps[0].traffic;
  t.dwellBytes = 1000;
  t.dwellFrames = 10;
  t.dwellRetries = 2;
  finishApDwell(gTable, 6, 250000);  // 250ms
  TEST_ASSERT_TRUE(t.measured);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4000.0f, t.bytesPerSec);  // 最初はそのまま
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 40.0f, t.framesPerSec);
  TEST_ASSERT_EQUAL_UINT32(0, t.dwellBytes);
  float retry = 0.0f;
  TEST_ASSERT_TRUE(apRetryPct(t, retry));  // 10 × 5 = 50 サンプル相当
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, retry);

  finishApDwell(gTable, 6, 250000);  // 何も無かった滞在
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4000.0f * (1.0f - params::kApTrafficAlpha), t.bytesPerSec);

  // 別の ch の滞在では変えない
  const float before = gTable.aps[1].traffic.bytesPerSec;
  finishApDwell(gTable, 6, 250000);
  TEST_ASSERT_FALSE(gTable.aps[1].traffic.measured);
  TEST_ASSERT_EQUAL_FLOAT(before, gTable.aps[1].traffic.bytesPerSec);
}

// 一時停止で中断した滞在の数は、次の滞在を始めるときに捨てる（平均に入れない）
static void test_discard_dwell() {
  reset();
  const uint8_t* ap1 = gTable.aps[0].bssid;
  accountDataFrame(gTable, gStations, dataFrame(ap1, kSta1, true, false, true), 1000, 6, 1);
  discardApDwell(gTable);
  const ApTraffic& t = gTable.aps[0].traffic;
  TEST_ASSERT_EQUAL_UINT32(0, t.dwellBytes);
  TEST_ASSERT_EQUAL_UINT32(0, t.dwellFrames);
  TEST_ASSERT_EQUAL_UINT32(0, t.dwellRetries);
  TEST_ASSERT_FALSE(t.measured);
  // やり直した滞在の分だけが平均に入る
  accountDataFrame(gTable, gStations, dataFrame(ap1, kSta1, true, false, false), 500, 6, 1);
  finishApDwell(gTable, 6, 250000);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 2000.0f, t.bytesPerSec);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 4.0f, t.framesPerSec);
}

static void test_retry_needs_samples() {
  ApTraffic t;
  float retry = 0.0f;
  TEST_ASSERT_FALSE(apRetryPct(t, retry));
  t.measured = true;
  t.framesPerDwell = 3.0f;  // 3 × 5 = 15 < 20
  t.retriesPerDwell = 1.0f;
  TEST_ASSERT_FALSE(apRetryPct(t, retry));
}

static void test_upsert_keeps_traffic() {
  reset();
  gTable.aps[0].traffic.bytesPerSec = 1234.0f;
  gTable.aps[0].traffic.stations = 3;
  ApInfo beacon = makeAp(1, 6, -55);  // 同じ BSSID のビーコン
  upsertAp(gTable, beacon, 2);
  TEST_ASSERT_EQUAL_INT8(-55, gTable.aps[0].rssi);
  TEST_ASSERT_EQUAL_FLOAT(1234.0f, gTable.aps[0].traffic.bytesPerSec);
  TEST_ASSERT_EQUAL_UINT8(3, gTable.aps[0].traffic.stations);
}

void runApTrafficTests() {
  RUN_TEST(test_direction_and_channel);
  RUN_TEST(test_unknown_ap_ignored);
  RUN_TEST(test_moving_average);
  RUN_TEST(test_discard_dwell);
  RUN_TEST(test_retry_needs_samples);
  RUN_TEST(test_upsert_keeps_traffic);
}
