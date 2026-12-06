// 実機で受信したビーコン（fixtures/beacons.h）で解析を確かめる。
#include <unity.h>

#include <cstring>

#include "core/frame_parser.h"
#include "core/ie_parser.h"
#include "fixtures/beacons.h"

using namespace airscope;

static void test_fixture_wpa2_ch1() {
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(fixtures::kBeaconWpa2Ch1, fixtures::kBeaconWpa2Ch1Len, ap));
  TEST_ASSERT_EQUAL_STRING("xxxxxxxxxxxxxxx", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(1, ap.channel);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2), static_cast<int>(ap.security));
  TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::None), static_cast<int>(ap.second));
  TEST_ASSERT_TRUE(ap.phyB);
  TEST_ASSERT_TRUE(ap.phyG);
  TEST_ASSERT_TRUE(ap.phyN);
  TEST_ASSERT_FALSE(ap.phyAx);
  TEST_ASSERT_FALSE(ap.hasBssLoad);
  const uint8_t dummy[6] = {0x02, 0, 0, 0, 0, 0x01};
  TEST_ASSERT_EQUAL_MEMORY(dummy, ap.bssid, 6);
}

static void test_fixture_hidden_ch8() {
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(fixtures::kBeaconHiddenCh8, fixtures::kBeaconHiddenCh8Len, ap));
  TEST_ASSERT_EQUAL_STRING("", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(8, ap.channel);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2), static_cast<int>(ap.security));
  TEST_ASSERT_TRUE(ap.phyN);
  TEST_ASSERT_TRUE(ap.hasBssLoad);
  TEST_ASSERT_EQUAL_UINT16(1, ap.bssLoadStations);
  TEST_ASSERT_EQUAL_UINT8(16, ap.bssLoadUtil);
}

static void test_fixture_bss_load_ch10() {
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(fixtures::kBeaconBssLoadCh10, fixtures::kBeaconBssLoadCh10Len, ap));
  TEST_ASSERT_EQUAL_STRING("xxxxxxxxxxxxxx", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(10, ap.channel);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2), static_cast<int>(ap.security));
  TEST_ASSERT_TRUE(ap.hasBssLoad);
  TEST_ASSERT_EQUAL_UINT16(4, ap.bssLoadStations);
  TEST_ASSERT_EQUAL_UINT8(14, ap.bssLoadUtil);
}

// 匿名化済みのものをもう一度匿名化しても変わらない
static void test_fixture_already_anonymized() {
  uint8_t copy[sizeof(fixtures::kBeaconBssLoadCh10)];
  std::memcpy(copy, fixtures::kBeaconBssLoadCh10, sizeof(copy));
  TEST_ASSERT_TRUE(anonymizeBeacon(copy, sizeof(copy), 10));
  TEST_ASSERT_EQUAL_MEMORY(fixtures::kBeaconBssLoadCh10, copy, sizeof(copy));
}

static void test_frame_length_without_fcs() {
  TEST_ASSERT_EQUAL_size_t(245, frameLengthWithoutFcs(249, 249));  // 全部コピー：FCS を除く
  TEST_ASSERT_EQUAL_size_t(384, frameLengthWithoutFcs(500, 384));  // 途中で切った：そのまま
  TEST_ASSERT_EQUAL_size_t(0, frameLengthWithoutFcs(3, 3));
}

// FCS を IE として読むと値が化ける（ここでは FCS が DS=ch11 に見える場合）
static void test_fcs_is_not_parsed_as_ie() {
  const size_t n = fixtures::kBeaconWpa2Ch1Len;
  uint8_t frame[sizeof(fixtures::kBeaconWpa2Ch1) + kFcsLength];
  std::memcpy(frame, fixtures::kBeaconWpa2Ch1, n);
  const uint8_t fcs[kFcsLength] = {0x03, 0x01, 0x0B, 0x00};
  std::memcpy(frame + n, fcs, kFcsLength);

  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(frame, frameLengthWithoutFcs(sizeof(frame), sizeof(frame)), ap));
  TEST_ASSERT_EQUAL_UINT8(1, ap.channel);

  ApInfo wrong;
  TEST_ASSERT_TRUE(parseBeacon(frame, sizeof(frame), wrong));
  TEST_ASSERT_EQUAL_UINT8(11, wrong.channel);
}

void runFixtureTests() {
  RUN_TEST(test_fixture_wpa2_ch1);
  RUN_TEST(test_fixture_hidden_ch8);
  RUN_TEST(test_fixture_bss_load_ch10);
  RUN_TEST(test_fixture_already_anonymized);
  RUN_TEST(test_frame_length_without_fcs);
  RUN_TEST(test_fcs_is_not_parsed_as_ie);
}
