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

static void test_full_table_prefers_replacing_stale_aps() {
  gTable = ApTable{};
  for (size_t i = 0; i < params::kMaxAps; ++i) {
    ApInfo ap = makeAp(static_cast<uint8_t>(i), 1, -40);
    mergeScan(gTable, &ap, 1, 1);
  }
  // スキャン 2 では AP5 だけが見えない（ほかは見えている）
  for (size_t i = 0; i < params::kMaxAps; ++i) {
    if (i == 5) continue;
    ApInfo ap = makeAp(static_cast<uint8_t>(i), 1, -40);
    mergeScan(gTable, &ap, 1, 2);
  }
  // 新しい AP は弱くても、今回見えていない AP5 と入れ替わる
  ApInfo fresh = makeAp(200, 6, -90);
  mergeScan(gTable, &fresh, 1, 2);
  TEST_ASSERT_EQUAL_UINT8(params::kMaxAps, gTable.count);
  bool found5 = false;
  bool found200 = false;
  for (uint8_t i = 0; i < gTable.count; ++i) {
    if (gTable.aps[i].bssid[5] == 5) found5 = true;
    if (gTable.aps[i].bssid[5] == 200) found200 = true;
  }
  TEST_ASSERT_FALSE(found5);
  TEST_ASSERT_TRUE(found200);
}

static void test_expired_aps_are_removed_before_merge() {
  gTable = ApTable{};
  for (size_t i = 0; i < params::kMaxAps; ++i) {
    ApInfo ap = makeAp(static_cast<uint8_t>(i), 1, -40);
    mergeScan(gTable, &ap, 1, 1);
  }
  // 1 回目の後、3 回見えなかった → スキャン 4 の統合前に全部消え、新しい AP が入る
  ApInfo fresh = makeAp(200, 6, -90);
  mergeScan(gTable, &fresh, 1, 4);
  TEST_ASSERT_EQUAL_UINT8(1, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(200, gTable.aps[0].bssid[5]);
}

static void test_empty_scans_expire_everything() {
  gTable = ApTable{};
  ApInfo a[] = {makeAp(1, 1, -60), makeAp(2, 6, -70)};
  mergeScan(gTable, a, 2, 1);
  mergeScan(gTable, nullptr, 0, 2);
  mergeScan(gTable, nullptr, 0, 3);
  TEST_ASSERT_EQUAL_UINT8(2, gTable.count);
  mergeScan(gTable, nullptr, 0, 4);
  TEST_ASSERT_EQUAL_UINT8(0, gTable.count);
}

static void test_upsert_keeps_rssi_when_heard_off_channel() {
  gTable = ApTable{};
  upsertAp(gTable, makeAp(1, 6, -50), 1);
  ApInfo weak = makeAp(1, 6, -85);
  weak.hasBssLoad = true;
  upsertAp(gTable, weak, 1, false);  // 隣の ch で聞こえた弱いビーコン
  TEST_ASSERT_EQUAL_UINT8(1, gTable.count);
  TEST_ASSERT_EQUAL_INT8(-50, gTable.aps[0].rssi);  // RSSI は変えない
  TEST_ASSERT_TRUE(gTable.aps[0].hasBssLoad);      // ほかの情報は更新する
  upsertAp(gTable, makeAp(2, 1, -80), 1, false);   // 新しい AP はその値で入れる
  TEST_ASSERT_EQUAL_INT8(-80, gTable.aps[1].rssi);
}

static void test_expire_aps_by_round() {
  gTable = ApTable{};
  upsertAp(gTable, makeAp(1, 1, -50), 1);
  upsertAp(gTable, makeAp(2, 6, -50), 1);
  upsertAp(gTable, makeAp(1, 1, -50), 2);
  expireAps(gTable, 3);  // AP2 は 2 周見えていない → 残る
  TEST_ASSERT_EQUAL_UINT8(2, gTable.count);
  expireAps(gTable, 4);  // AP2 は 3 周見えていない → 消える
  TEST_ASSERT_EQUAL_UINT8(1, gTable.count);
  TEST_ASSERT_EQUAL_UINT8(1, gTable.aps[0].bssid[5]);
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
  RUN_TEST(test_full_table_prefers_replacing_stale_aps);
  RUN_TEST(test_expired_aps_are_removed_before_merge);
  RUN_TEST(test_empty_scans_expire_everything);
  RUN_TEST(test_upsert_keeps_rssi_when_heard_off_channel);
  RUN_TEST(test_expire_aps_by_round);
  RUN_TEST(test_sort_by_rssi_and_channel);
}
