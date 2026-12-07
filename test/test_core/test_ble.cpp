#include <unity.h>

#include <cstdlib>
#include <cstring>

#include "core/ble_adv.h"
#include "core/ble_stats.h"

using namespace airscope;

namespace {
// 公開されている形式に沿って作った広告データ（アドレスは含まない。UUID などはダミー）

// iBeacon：Flags + Apple（0x004C）サブタイプ 0x02、長さ 0x15
const uint8_t kIBeacon[] = {0x02, 0x01, 0x06, 0x1A, 0xFF, 0x4C, 0x00, 0x02, 0x15,
                            0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
                            0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00,
                            0x00, 0x01, 0x00, 0x02, 0xC5};
// Eddystone-UID：UUID 一覧（0xFEAA）+ Service Data（0xFEAA）
const uint8_t kEddystone[] = {0x02, 0x01, 0x06, 0x03, 0x03, 0xAA, 0xFE, 0x07, 0x16, 0xAA, 0xFE, 0x00, 0xEB, 0x01, 0x02};
// Apple 探す（オフライン検索）：サブタイプ 0x12
const uint8_t kAppleFindMy[] = {0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10, 0x00, 0x00, 0x00, 0x00,
                                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00};
// Apple Nearby（iPhone など）：サブタイプ 0x10
const uint8_t kAppleNearby[] = {0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x00, 0x00, 0x00, 0x0C, 0x18};
// Microsoft（Swift Pair など）
const uint8_t kMicrosoft[] = {0x09, 0xFF, 0x06, 0x00, 0x03, 0x00, 0x80, 0x00, 0x00, 0x00};
// Google Fast Pair：UUID 一覧（0xFE2C）+ Service Data
const uint8_t kFastPair[] = {0x03, 0x03, 0x2C, 0xFE, 0x06, 0x16, 0x2C, 0xFE, 0x00, 0x00, 0x00, 0x02, 0x0A, 0xF6};
// Samsung（会社 ID 0x0075）
const uint8_t kSamsung[] = {0x02, 0x01, 0x1A, 0x06, 0xFF, 0x75, 0x00, 0x42, 0x09, 0x01};
// Tile（0xFEED）
const uint8_t kTile[] = {0x02, 0x01, 0x06, 0x03, 0x03, 0xED, 0xFE, 0x05, 0x16, 0xED, 0xFE, 0x01, 0x02};
// その他のメーカー（Nordic 0x0059）だけ
const uint8_t kOtherMaker[] = {0x05, 0xFF, 0x59, 0x00, 0x01, 0x02};
// 手がかりなし（Flags と機器名だけ。機器名は読まない）
const uint8_t kNameOnly[] = {0x02, 0x01, 0x06, 0x05, 0x09, 'T', 'E', 'S', 'T'};

BleKind kindOf(const uint8_t* data, size_t len) {
  BleAdvInfo info;
  parseAdvertisement(data, len, info);
  return classifyBle(info);
}

const uint8_t kAddrA[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
const uint8_t kAddrB[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
}  // namespace

static void test_parse_fields() {
  BleAdvInfo info;
  TEST_ASSERT_TRUE(parseAdvertisement(kIBeacon, sizeof(kIBeacon), info));
  TEST_ASSERT_TRUE(info.hasFlags);
  TEST_ASSERT_EQUAL_HEX8(0x06, info.flags);
  TEST_ASSERT_TRUE(info.hasCompany);
  TEST_ASSERT_EQUAL_HEX16(company::kApple, info.companyId);
  TEST_ASSERT_TRUE(info.hasAppleType);
  TEST_ASSERT_EQUAL_HEX8(apple::kIBeacon, info.appleType);

  TEST_ASSERT_TRUE(parseAdvertisement(kEddystone, sizeof(kEddystone), info));
  TEST_ASSERT_EQUAL_UINT8(1, info.serviceUuidCount);  // 一覧と Service Data の同じ UUID は 1 つ
  TEST_ASSERT_EQUAL_HEX16(uuid16::kEddystone, info.serviceUuids[0]);
  TEST_ASSERT_FALSE(info.hasCompany);

  const uint8_t tx[] = {0x02, 0x0A, 0xF4};
  TEST_ASSERT_TRUE(parseAdvertisement(tx, sizeof(tx), info));
  TEST_ASSERT_TRUE(info.hasTxPower);
  TEST_ASSERT_EQUAL_INT8(-12, info.txPower);
}

static void test_classify_kinds() {
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Beacon), static_cast<int>(kindOf(kIBeacon, sizeof(kIBeacon))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Beacon), static_cast<int>(kindOf(kEddystone, sizeof(kEddystone))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Tracker), static_cast<int>(kindOf(kAppleFindMy, sizeof(kAppleFindMy))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::AppleDevice), static_cast<int>(kindOf(kAppleNearby, sizeof(kAppleNearby))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Microsoft), static_cast<int>(kindOf(kMicrosoft, sizeof(kMicrosoft))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Google), static_cast<int>(kindOf(kFastPair, sizeof(kFastPair))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Samsung), static_cast<int>(kindOf(kSamsung, sizeof(kSamsung))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Tracker), static_cast<int>(kindOf(kTile, sizeof(kTile))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::OtherMaker), static_cast<int>(kindOf(kOtherMaker, sizeof(kOtherMaker))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Unknown), static_cast<int>(kindOf(kNameOnly, sizeof(kNameOnly))));
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Unknown), static_cast<int>(kindOf(nullptr, 0)));
  // Google の会社 ID
  const uint8_t google[] = {0x04, 0xFF, 0xE0, 0x00, 0x01};
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::Google), static_cast<int>(kindOf(google, sizeof(google))));
  // Apple の会社 ID だけ（サブタイプなし）は Apple の端末
  const uint8_t appleShort[] = {0x03, 0xFF, 0x4C, 0x00};
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::AppleDevice), static_cast<int>(kindOf(appleShort, sizeof(appleShort))));
}

static void test_malformed() {
  BleAdvInfo info;
  // AD がデータの外にはみ出す：そこまでの結果で false
  const uint8_t overrun[] = {0x02, 0x01, 0x06, 0x09, 0xFF, 0x4C, 0x00};
  TEST_ASSERT_FALSE(parseAdvertisement(overrun, sizeof(overrun), info));
  TEST_ASSERT_TRUE(info.hasFlags);
  TEST_ASSERT_FALSE(info.hasCompany);
  // 長さ 0 の AD で止まる（後ろは埋め草）
  const uint8_t padded[] = {0x02, 0x01, 0x06, 0x00, 0x03, 0xFF, 0x4C, 0x00};
  TEST_ASSERT_TRUE(parseAdvertisement(padded, sizeof(padded), info));
  TEST_ASSERT_FALSE(info.hasCompany);
  // type だけで中身が無い AD、Manufacturer が 1 バイトだけ
  const uint8_t shortAds[] = {0x01, 0x01, 0x02, 0xFF, 0x4C, 0x01, 0x16};
  TEST_ASSERT_TRUE(parseAdvertisement(shortAds, sizeof(shortAds), info));
  TEST_ASSERT_FALSE(info.hasFlags);
  TEST_ASSERT_FALSE(info.hasCompany);
  TEST_ASSERT_EQUAL_UINT8(0, info.serviceUuidCount);
  // 長さバイトだけで type が無い
  const uint8_t lenOnly[] = {0x02, 0x01, 0x06, 0x01};
  TEST_ASSERT_FALSE(parseAdvertisement(lenOnly, sizeof(lenOnly), info));
  // UUID が奇数バイト、上限を超える数
  const uint8_t manyUuids[] = {0x0C, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05, 0x00, 0x06};
  TEST_ASSERT_TRUE(parseAdvertisement(manyUuids, sizeof(manyUuids), info));
  TEST_ASSERT_EQUAL_UINT8(kMaxBleServiceUuids, info.serviceUuidCount);
  // 空
  TEST_ASSERT_TRUE(parseAdvertisement(kIBeacon, 0, info));
  TEST_ASSERT_FALSE(info.hasFlags);
}

static void test_fuzz_parse() {
  srand(12345);
  uint8_t buf[params::kBleAdvMaxBytes];
  BleAdvInfo info;
  for (int iter = 0; iter < 20000; ++iter) {
    const size_t len = static_cast<size_t>(rand()) % (sizeof(buf) + 1);
    for (size_t i = 0; i < len; ++i) buf[i] = static_cast<uint8_t>(rand());
    // 長さはちょうど len の領域にコピーして、はみ出し読みを ASan で見つけられるようにする
    uint8_t* exact = static_cast<uint8_t*>(std::malloc(len == 0 ? 1 : len));
    std::memcpy(exact, buf, len);
    parseAdvertisement(exact, len, info);
    const int k = static_cast<int>(classifyBle(info));
    TEST_ASSERT_TRUE(k >= 0 && k < static_cast<int>(kBleKindCount));
    TEST_ASSERT_TRUE(info.serviceUuidCount <= kMaxBleServiceUuids);
    std::free(exact);
  }
}

static void test_device_table() {
  static BleDeviceTable t;
  t = BleDeviceTable{};
  noteBleAdvertisement(t, kAddrA, 1, -60, BleKind::Unknown, 1000);
  noteBleAdvertisement(t, kAddrA, 1, -55, BleKind::AppleDevice, 1100);
  noteBleAdvertisement(t, kAddrA, 1, -58, BleKind::Unknown, 1200);  // 不明では種類を戻さない
  noteBleAdvertisement(t, kAddrA, 0, -70, BleKind::Unknown, 1300);  // 同じアドレスでも種類が違えば別
  noteBleAdvertisement(t, kAddrB, 1, -80, BleKind::Beacon, 1400);
  noteBleAdvertisement(t, nullptr, 1, -80, BleKind::Beacon, 1400);  // 無視
  TEST_ASSERT_EQUAL_UINT16(3, t.count);
  TEST_ASSERT_EQUAL(static_cast<int>(BleKind::AppleDevice), static_cast<int>(t.devices[0].kind));
  TEST_ASSERT_EQUAL_INT8(-58, t.devices[0].rssi);
  TEST_ASSERT_EQUAL_UINT32(3, t.devices[0].advCount);

  // 30 秒見えなければ消す
  expireBleDevices(t, 1000 + params::kBleExpireMs);  // A(1) は 1200 に見えているので残る
  TEST_ASSERT_EQUAL_UINT16(3, t.count);
  expireBleDevices(t, 1300 + params::kBleExpireMs);
  TEST_ASSERT_EQUAL_UINT16(1, t.count);
  TEST_ASSERT_EQUAL_MEMORY(kAddrB, t.devices[0].addr, 6);
}

static void test_device_table_full_and_wrap() {
  static BleDeviceTable t;
  t = BleDeviceTable{};
  const uint32_t base = 0xFFFFF000u;  // millis が一周する手前
  uint8_t addr[6] = {0x06, 0, 0, 0, 0, 0};  // kAddrB と重ならないアドレス
  for (size_t i = 0; i < params::kBleMaxDevices; ++i) {
    addr[4] = static_cast<uint8_t>(i >> 8);
    addr[5] = static_cast<uint8_t>(i);
    noteBleAdvertisement(t, addr, 1, -60, BleKind::Unknown, base + static_cast<uint32_t>(i) * 20);
  }
  TEST_ASSERT_EQUAL_UINT16(params::kBleMaxDevices, t.count);
  // 満杯：一周した後の時刻で入れても、最も古い（最初の）機器と入れ替わる
  noteBleAdvertisement(t, kAddrB, 1, -40, BleKind::Beacon, 0x00000100u);
  TEST_ASSERT_EQUAL_UINT16(params::kBleMaxDevices, t.count);
  TEST_ASSERT_EQUAL_MEMORY(kAddrB, t.devices[0].addr, 6);
  // 一周をまたいでも 30 秒経っていない機器は消さない
  expireBleDevices(t, 0x00000200u);
  TEST_ASSERT_EQUAL_UINT16(params::kBleMaxDevices, t.count);
}

static void test_rssi_buckets_and_summary() {
  TEST_ASSERT_EQUAL_UINT32(0, bleRssiBucket(-30));
  TEST_ASSERT_EQUAL_UINT32(0, bleRssiBucket(-50));
  TEST_ASSERT_EQUAL_UINT32(1, bleRssiBucket(-51));
  TEST_ASSERT_EQUAL_UINT32(4, bleRssiBucket(-90));
  TEST_ASSERT_EQUAL_UINT32(5, bleRssiBucket(-91));
  TEST_ASSERT_EQUAL_UINT32(5, bleRssiBucket(-128));
  TEST_ASSERT_EQUAL_UINT32(0, bleRssiBucket(127));

  static BleDeviceTable t;
  t = BleDeviceTable{};
  noteBleAdvertisement(t, kAddrA, 1, -45, BleKind::AppleDevice, 0);
  noteBleAdvertisement(t, kAddrB, 1, -95, BleKind::AppleDevice, 0);
  BleRate rate;
  BleSummary s;
  summarizeBle(t, rate, s);
  TEST_ASSERT_EQUAL_UINT16(2, s.devices);
  TEST_ASSERT_FALSE(s.hasRate);
  TEST_ASSERT_EQUAL_UINT16(1, s.rssiBuckets[0]);
  TEST_ASSERT_EQUAL_UINT16(1, s.rssiBuckets[params::kBleRssiBucketCount - 1]);
  TEST_ASSERT_EQUAL_UINT16(2, s.kinds[static_cast<size_t>(BleKind::AppleDevice)]);
  TEST_ASSERT_EQUAL_UINT16(0, s.kinds[static_cast<size_t>(BleKind::Unknown)]);
}

static void test_adv_rate() {
  BleRate r;
  r.update(10000);  // 区間を始める
  for (int i = 0; i < 20; ++i) r.note(10000 + i * 10);
  TEST_ASSERT_FALSE(r.hasValue);
  r.update(11000);  // 1 区間終わり：20/s
  TEST_ASSERT_TRUE(r.hasValue);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f, r.perSec);
  for (int i = 0; i < 10; ++i) r.note(11000 + i * 10);
  r.update(12000);  // 10/s を平均に
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20.0f + params::kBleRateAlpha * (10.0f - 20.0f), r.perSec);
  const float before = r.perSec;
  r.update(14000);  // 2 区間空いた：0 を 2 回入れる
  const float k = 1.0f - params::kBleRateAlpha;
  TEST_ASSERT_FLOAT_WITHIN(0.01f, before * k * k, r.perSec);
  r.update(100000);  // 長く空いたら 0
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, r.perSec);
}

void runBleTests() {
  RUN_TEST(test_parse_fields);
  RUN_TEST(test_classify_kinds);
  RUN_TEST(test_malformed);
  RUN_TEST(test_fuzz_parse);
  RUN_TEST(test_device_table);
  RUN_TEST(test_device_table_full_and_wrap);
  RUN_TEST(test_rssi_buckets_and_summary);
  RUN_TEST(test_adv_rate);
}
