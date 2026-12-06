#include <unity.h>

#include "core/airtime.h"

using namespace airscope;

static RxRate legacy(uint8_t rate) {
  RxRate r;
  r.sigMode = 0;
  r.rate = rate;
  return r;
}

static RxRate ht(uint8_t mcs, bool cwb40, bool sgi) {
  RxRate r;
  r.sigMode = 1;
  r.mcs = mcs;
  r.cwb40 = cwb40;
  r.sgi = sgi;
  return r;
}

static void test_11b_long_and_short_preamble() {
  // 1Mbps 長プリアンブル、100 バイト：192 + 800 = 992µs
  TEST_ASSERT_EQUAL_UINT32(1000, phyRateKbps(legacy(0x00)));
  TEST_ASSERT_EQUAL_UINT32(992, airtimeUs(legacy(0x00), 100));
  // 11Mbps 短プリアンブル、110 バイト：96 + 80 = 176µs
  TEST_ASSERT_EQUAL_UINT32(176, airtimeUs(legacy(0x07), 110));
  // 5.5Mbps 長：192 + ceil(8000 * 11 / 5500) = 192 + 16
  TEST_ASSERT_EQUAL_UINT32(208, airtimeUs(legacy(0x02), 11));
}

static void test_11g() {
  // 54Mbps、1500 バイト：20 + ceil(12000000 / 54000) = 20 + 223
  TEST_ASSERT_EQUAL_UINT32(54000, phyRateKbps(legacy(0x0C)));
  TEST_ASSERT_EQUAL_UINT32(243, airtimeUs(legacy(0x0C), 1500));
  // 6Mbps、14 バイト（ACK）：20 + ceil(112000 / 6000) = 20 + 19
  TEST_ASSERT_EQUAL_UINT32(39, airtimeUs(legacy(0x0B), 14));
}

static void test_11n() {
  TEST_ASSERT_EQUAL_UINT32(65000, phyRateKbps(ht(7, false, false)));
  TEST_ASSERT_EQUAL_UINT32(72222, phyRateKbps(ht(7, false, true)));
  TEST_ASSERT_EQUAL_UINT32(135000, phyRateKbps(ht(7, true, false)));
  TEST_ASSERT_EQUAL_UINT32(150000, phyRateKbps(ht(7, true, true)));
  // MCS7 20MHz、1300 バイト：36（HT-mixed のプリアンブル）+ 160 = 196µs
  TEST_ASSERT_EQUAL_UINT32(196, airtimeUs(ht(7, false, false), 1300));
  TEST_ASSERT_EQUAL_UINT32(36, preambleUs(ht(0, false, false)));
}

static void test_unknown_rates_are_zero() {
  TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(legacy(0x04), 100));  // 欠番
  TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(legacy(0x1F), 100));  // 範囲外
  TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(ht(8, false, false), 100));  // 2 ストリーム
  RxRate vht;
  vht.sigMode = 3;
  TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(vht, 100));
  TEST_ASSERT_EQUAL_UINT32(0, preambleUs(vht));
}

void runAirtimeTests() {
  RUN_TEST(test_11b_long_and_short_preamble);
  RUN_TEST(test_11g);
  RUN_TEST(test_11n);
  RUN_TEST(test_unknown_rates_are_zero);
}
