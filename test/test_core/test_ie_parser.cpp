#include <unity.h>

#include "core/ie_parser.h"
#include "frame_builder.h"

using namespace airscope;

// RSN IE を作る（AKM を count 個）
static void putRsn(FrameBuilder& f, const uint8_t* akms, size_t count) {
  f.put(48);
  f.put(static_cast<uint8_t>(2 + 4 + 2 + 4 + 2 + 4 * count + 2));
  f.put({0x01, 0x00});              // Version
  f.put({0x00, 0x0F, 0xAC, 0x04});  // Group: CCMP
  f.put({0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04});  // Pairwise 1 個: CCMP
  f.put(static_cast<uint8_t>(count));
  f.put(0x00);
  for (size_t i = 0; i < count; ++i) f.put({0x00, 0x0F, 0xAC, akms[i]});
  f.put({0x00, 0x00});  // RSN Capabilities
}
static void putRsn(FrameBuilder& f, std::initializer_list<uint8_t> akms) {
  putRsn(f, akms.begin(), akms.size());
}

static void test_basic_beacon() {
  FrameBuilder f;
  f.beaconHeader(9, true);
  f.ssid("Home-AP");
  f.ie(1, {0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24});  // 1/2/5.5/11 + 6/9/12/18
  f.ie(3, {6});
  f.ie(11, {0x05, 0x00, 0x80, 0x00, 0x00});  // 5 台、利用率 128/255
  f.ie(45, {0x2C, 0x01});                    // HT Cap（中身は見ない）
  f.ie(61, {6, 0x05, 0, 0, 0, 0});           // HT Op：セカンダリ上、40MHz 可
  putRsn(f, {2});

  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("Home-AP", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(9, ap.bssid[5]);
  TEST_ASSERT_EQUAL_UINT8(6, ap.channel);
  TEST_ASSERT_TRUE(ap.phyB);
  TEST_ASSERT_TRUE(ap.phyG);
  TEST_ASSERT_TRUE(ap.phyN);
  TEST_ASSERT_FALSE(ap.phyAx);
  TEST_ASSERT_TRUE(ap.hasBssLoad);
  TEST_ASSERT_EQUAL_UINT16(5, ap.bssLoadStations);
  TEST_ASSERT_EQUAL_UINT8(128, ap.bssLoadUtil);
  TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::Above), static_cast<int>(ap.second));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2), static_cast<int>(ap.security));
}

static void test_hidden_ssid_and_open() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ie(0, {0, 0, 0, 0});  // 全部 0 の SSID
  f.ie(3, {11});
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("", ap.ssid);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Open), static_cast<int>(ap.security));
  TEST_ASSERT_FALSE(ap.hasBssLoad);

  FrameBuilder g;
  g.beaconHeader(2, true);  // Privacy だけ → WEP
  g.ie(0, {});
  ApInfo wep;
  TEST_ASSERT_TRUE(parseBeacon(g.buf, g.len, wep));
  TEST_ASSERT_EQUAL_STRING("", wep.ssid);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wep), static_cast<int>(wep.security));
}

static void test_ht_op_below_and_20mhz_only() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ie(61, {11, 0x07, 0, 0, 0, 0});  // 下、40MHz 可
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::Below), static_cast<int>(ap.second));
  TEST_ASSERT_EQUAL_UINT8(11, ap.channel);  // DS が無いので HT Op の primary

  FrameBuilder g;
  g.beaconHeader(1, false);
  g.ie(61, {1, 0x01, 0, 0, 0, 0});  // オフセットはあるが 20MHz のみ
  TEST_ASSERT_TRUE(parseBeacon(g.buf, g.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::None), static_cast<int>(ap.second));
}

static void test_he_capabilities() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ie(255, {35, 0x01, 0x02, 0x03});
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_TRUE(ap.phyAx);
  TEST_ASSERT_EQUAL_STRING("ax", standardLabel(ap));
}

static void test_rsn_variants() {
  struct Case {
    uint8_t akms[2];
    size_t count;
    Security expect;
  };
  const Case cases[] = {
      {{8, 0}, 1, Security::Wpa3},
      {{2, 8}, 2, Security::Wpa2Wpa3},
      {{1, 0}, 1, Security::Enterprise},
      {{18, 0}, 1, Security::Owe},
  };
  for (const Case& c : cases) {
    FrameBuilder f;
    f.beaconHeader(1, true);
    putRsn(f, c.akms, c.count);
    ApInfo ap;
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL(static_cast<int>(c.expect), static_cast<int>(ap.security));
  }
}

static void test_wpa_vendor_ie() {
  FrameBuilder f;
  f.beaconHeader(1, true);
  f.ie(221, {0x00, 0x50, 0xF2, 0x01, 0x01, 0x00});  // WPA v1
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa), static_cast<int>(ap.security));

  putRsn(f, {2});  // WPA + WPA2
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::WpaWpa2), static_cast<int>(ap.security));
}

static void test_truncated_ie_stops_parsing() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ssid("AP");
  f.ie(3, {1});
  const size_t cut = f.len;
  f.ie(11, {0x05, 0x00, 0x80, 0x00, 0x00});
  ApInfo ap;
  // BSS Load の途中で切れている → それより前は読める
  TEST_ASSERT_TRUE(parseBeacon(f.buf, cut + 4, ap));
  TEST_ASSERT_EQUAL_STRING("AP", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(1, ap.channel);
  TEST_ASSERT_FALSE(ap.hasBssLoad);
  // IE の長さが 255 と嘘をついていても範囲外を読まない
  FrameBuilder g;
  g.beaconHeader(1, false);
  g.put({0, 255, 'a'});
  TEST_ASSERT_TRUE(parseBeacon(g.buf, g.len, ap));
  TEST_ASSERT_EQUAL_STRING("", ap.ssid);
  // 固定部が足りない
  TEST_ASSERT_FALSE(parseBeacon(f.buf, 30, ap));
}

static void test_not_a_beacon() {
  FrameBuilder f;
  f.put({0x40, 0x00, 0x00, 0x00});  // プローブ要求
  f.putBroadcast();
  f.putMac(1);
  f.putBroadcast();
  f.put({0, 0});
  for (int i = 0; i < 12; ++i) f.put(0);
  ApInfo ap;
  TEST_ASSERT_FALSE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_FALSE(anonymizeBeacon(f.buf, f.len, 1));
}

static void test_anonymize_beacon() {
  FrameBuilder f;
  f.beaconHeader(0x33, true);
  f.buf[10] = 0xAA;  // 本物っぽい MAC にしておく
  f.buf[16] = 0xAA;
  f.ssid("MyHome");
  f.ie(3, {6});
  f.ie(221, {0x00, 0x50, 0xF2, 0x04, 'S', 'N', '1', '2', '3'});  // WPS（機器情報が入る）
  f.ie(221, {0x00, 0x50, 0xF2, 0x01, 0x01, 0x00});                // WPA は残す
  f.ie(114, {'m', 'e', 's', 'h'});                                // Mesh ID
  const size_t lenBefore = f.len;

  TEST_ASSERT_TRUE(anonymizeBeacon(f.buf, f.len, 5));
  TEST_ASSERT_EQUAL(lenBefore, f.len);
  // addr1 はブロードキャストのまま、addr2/3 はダミー
  TEST_ASSERT_EQUAL_UINT8(0xFF, f.buf[4]);
  const uint8_t dummy[6] = {0x02, 0, 0, 0, 0, 5};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(dummy, f.buf + 10, 6);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(dummy, f.buf + 16, 6);

  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("xxxxxx", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(6, ap.channel);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa), static_cast<int>(ap.security));
  // WPS と Mesh ID の中身が消えている
  bool foundSerial = false;
  bool foundMesh = false;
  for (size_t i = 0; i + 3 <= f.len; ++i) {
    if (f.buf[i] == 'S' && f.buf[i + 1] == 'N' && f.buf[i + 2] == '1') foundSerial = true;
    if (f.buf[i] == 'm' && f.buf[i + 1] == 'e' && f.buf[i + 2] == 's') foundMesh = true;
  }
  TEST_ASSERT_FALSE(foundSerial);
  TEST_ASSERT_FALSE(foundMesh);
}

void runIeParserTests() {
  RUN_TEST(test_basic_beacon);
  RUN_TEST(test_hidden_ssid_and_open);
  RUN_TEST(test_ht_op_below_and_20mhz_only);
  RUN_TEST(test_he_capabilities);
  RUN_TEST(test_rsn_variants);
  RUN_TEST(test_wpa_vendor_ie);
  RUN_TEST(test_truncated_ie_stops_parsing);
  RUN_TEST(test_not_a_beacon);
  RUN_TEST(test_anonymize_beacon);
}
