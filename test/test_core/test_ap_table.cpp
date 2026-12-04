#include <unity.h>

#include "core/ap_table.h"
#include "test_helpers.h"

using namespace airscope;

static ApTable gTable;  // 大きいので静的に置く

static void test_merge_adds_and_updates() {
  gTable = ApTable{};
  ApInfo scan1[] = {makeAp(1, 1, -60), makeAp(2, 6, -70)};
  mergeScan(gTable, scan1, 2, 1);
  TEST_ASSERT_EQUAL_UINT8(2, gTable.count);

  ApInfo scan2[] = {makeAp(1, 1, -40)};  // 同じ BSSID は更新
  mergeScan(gTable, scan2, 1, 2);
  TEST_ASSERT_EQUAL_UINT8(2, gTable.count);
  TEST_ASSERT_EQUAL_INT8(-40, gTable.aps[0].rssi);
  TEST_ASSERT_EQUAL_UINT32(2, gTable.aps[0].lastSeenScan);
  TEST_ASSERT_EQUAL_UINT32(1, gTable.aps[1].lastSeenScan);
}

static void test_merge_expires_after_missed_scans() {
  gTable = ApTable{};
  ApInfo a[] = {makeAp(1, 1, -60), makeAp(2, 6, -70)};
  mergeScan(gTable, a, 2, 1);
  ApInfo onlyFirst[] = {makeAp(1, 1, -60)};
  mergeScan(gTable, onlyFirst, 1, 2);  // AP2 は 1 回見えない
  mergeScan(gTable, onlyFirst, 1, 3);  // 2 回見えない → まだ残る
  TEST_ASSERT_EQUAL_UINT8(2, gTable.count);
  mergeScan(gTable, onlyFirst, 1, 4);  // 3 回見えない → 消える
  TEST_ASSERT_EQUAL_UINT8(1, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(1, gTable.aps[0].bssid[5]);
}

static void test_merge_full_table_replaces_weakest() {
  gTable = ApTable{};
  for (size_t i = 0; i < params::kMaxAps; ++i) {
    ApInfo ap = makeAp(static_cast<uint8_t>(i), 1, static_cast<int8_t>(-50 - (i % 20)));
    mergeScan(gTable, &ap, 1, 1);
  }
  gTable.aps[10].rssi = -95;  // 最も弱い AP
  TEST_ASSERT_EQUAL_UINT8(params::kMaxAps, gTable.count);

  ApInfo weak = makeAp(200, 6, -99);  // 最弱より弱い → 入らない
  mergeScan(gTable, &weak, 1, 1);
  TEST_ASSERT_EQUAL_UINT8(params::kMaxAps, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(10, gTable.aps[10].bssid[5]);

  ApInfo strong = makeAp(201, 6, -30);  // 最弱と入れ替わる
  mergeScan(gTable, &strong, 1, 1);
  TEST_ASSERT_EQUAL_UINT8(params::kMaxAps, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(201, gTable.aps[10].bssid[5]);
}

static void test_sort_by_rssi_and_channel() {
  gTable = ApTable{};
  ApInfo scan[] = {makeAp(1, 11, -70), makeAp(2, 1, -50), makeAp(3, 6, -50), makeAp(4, 1, -80)};
  mergeScan(gTable, scan, 4, 1);
  uint8_t idx[params::kMaxAps];

  TEST_ASSERT_EQUAL(4, sortIndices(gTable, SortMode::Rssi, idx));
  // -50(ch1), -50(ch6), -70, -80
  TEST_ASSERT_EQUAL_UINT8(1, idx[0]);
  TEST_ASSERT_EQUAL_UINT8(2, idx[1]);
  TEST_ASSERT_EQUAL_UINT8(0, idx[2]);
  TEST_ASSERT_EQUAL_UINT8(3, idx[3]);

  sortIndices(gTable, SortMode::Channel, idx);
  // ch1(-50), ch1(-80), ch6, ch11
  TEST_ASSERT_EQUAL_UINT8(1, idx[0]);
  TEST_ASSERT_EQUAL_UINT8(3, idx[1]);
  TEST_ASSERT_EQUAL_UINT8(2, idx[2]);
  TEST_ASSERT_EQUAL_UINT8(0, idx[3]);
}

void runApTableTests() {
  RUN_TEST(test_merge_adds_and_updates);
  RUN_TEST(test_merge_expires_after_missed_scans);
  RUN_TEST(test_merge_full_table_replaces_weakest);
  RUN_TEST(test_sort_by_rssi_and_channel);
}
