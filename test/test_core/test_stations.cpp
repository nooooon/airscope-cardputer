#include <unity.h>

#include "core/stations.h"

using namespace airscope;

namespace {
// ダミーの MAC（ローカル管理アドレス）
struct Mac {
  uint8_t b[6];
};
Mac mac(uint8_t id) { return Mac{{0x02, 0x00, 0x00, 0x00, 0x01, id}}; }
Mac ap(uint8_t id) { return Mac{{0x02, 0x00, 0x00, 0x00, 0x00, id}}; }
StationTable gTable;
}  // namespace

static void test_note_and_count() {
  gTable = StationTable{};
  noteStation(gTable, mac(1).b, ap(1).b, 1);
  noteStation(gTable, mac(2).b, ap(1).b, 1);
  noteStation(gTable, mac(1).b, ap(1).b, 2);  // 同じ端末は 1 台
  noteStation(gTable, mac(3).b, ap(2).b, 2);
  TEST_ASSERT_EQUAL_UINT16(3, gTable.count);
  TEST_ASSERT_EQUAL_UINT16(2, countStations(gTable, ap(1).b));
  TEST_ASSERT_EQUAL_UINT16(1, countStations(gTable, ap(2).b));

  // 別の AP に移った端末
  noteStation(gTable, mac(2).b, ap(2).b, 3);
  TEST_ASSERT_EQUAL_UINT16(1, countStations(gTable, ap(1).b));
  TEST_ASSERT_EQUAL_UINT16(2, countStations(gTable, ap(2).b));
}

static void test_group_and_self_ignored() {
  gTable = StationTable{};
  const uint8_t broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  const uint8_t multicast[6] = {0x01, 0x00, 0x5E, 0x00, 0x00, 0x01};
  noteStation(gTable, broadcast, ap(1).b, 1);
  noteStation(gTable, multicast, ap(1).b, 1);
  noteStation(gTable, ap(1).b, ap(1).b, 1);
  TEST_ASSERT_EQUAL_UINT16(0, gTable.count);
}

static void test_expire() {
  gTable = StationTable{};
  noteStation(gTable, mac(1).b, ap(1).b, 1);
  noteStation(gTable, mac(2).b, ap(1).b, 3);
  expireStations(gTable, 3);  // 3 - 1 = 2 周：まだ残す
  TEST_ASSERT_EQUAL_UINT16(2, gTable.count);
  expireStations(gTable, 4);  // 4 - 1 = 3 周：消す
  TEST_ASSERT_EQUAL_UINT16(1, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(2, gTable.entries[0].mac[5]);
}

static void test_full_replaces_oldest() {
  gTable = StationTable{};
  for (size_t i = 0; i < params::kMaxStations; ++i) {
    Mac m = mac(static_cast<uint8_t>(i));
    m.b[4] = 0x10;
    noteStation(gTable, m.b, ap(1).b, i == 5 ? 1u : 10u);  // 6 番目だけ古い
  }
  TEST_ASSERT_EQUAL_UINT16(params::kMaxStations, gTable.count);
  Mac fresh = mac(0xEE);
  fresh.b[4] = 0x20;
  noteStation(gTable, fresh.b, ap(2).b, 11);
  TEST_ASSERT_EQUAL_UINT16(params::kMaxStations, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(0xEE, gTable.entries[5].mac[5]);
  TEST_ASSERT_EQUAL_UINT16(1, countStations(gTable, ap(2).b));
}

void runStationTests() {
  RUN_TEST(test_note_and_count);
  RUN_TEST(test_group_and_self_ignored);
  RUN_TEST(test_expire);
  RUN_TEST(test_full_replaces_oldest);
}
