// 境界・異常な入力のテスト（frame_parser・ie_parser・airtime）。MAC アドレスはダミー値。
#include <unity.h>

#include <cstring>

#include "core/airtime.h"
#include "core/frame_parser.h"
#include "core/ie_parser.h"
#include "frame_builder.h"

using namespace airscope;

namespace {

// Frame Control の 2 バイトだけ入れて、残りは 0 のバッファ
struct RawFrame {
  uint8_t buf[64] = {};
  RawFrame(uint8_t fc0, uint8_t fc1) {
    buf[0] = fc0;
    buf[1] = fc1;
  }
};

// need バイト未満は不正、need バイトちょうどで正しく読めて headerLength == need
void expectHeaderLength(uint8_t fc0, uint8_t fc1, size_t need) {
  RawFrame f(fc0, fc1);
  for (size_t n = 0; n < need; ++n) {
    TEST_ASSERT_FALSE_MESSAGE(parseFrameHeader(f.buf, n).valid, "短すぎるのに valid");
  }
  const FrameHeader h = parseFrameHeader(f.buf, need);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL(need, h.headerLength);
  // 余分にあっても同じ
  TEST_ASSERT_EQUAL(need, parseFrameHeader(f.buf, sizeof(f.buf)).headerLength);
}

uint8_t controlFc0(uint8_t sub) { return static_cast<uint8_t>((sub << 4) | 0x04); }

}  // namespace

// --- frame_parser ---

static void test_fp_zero_one_and_partial_lengths() {
  const uint8_t one[1] = {0x80};
  TEST_ASSERT_FALSE(parseFrameHeader(one, 0).valid);
  TEST_ASSERT_FALSE(parseFrameHeader(one, 1).valid);
  TEST_ASSERT_FALSE(parseFrameHeader(nullptr, 0).valid);
  // 管理（24）、+HTC（28）
  expectHeaderLength(0x80, 0x00, 24);
  expectHeaderLength(0x80, 0x80, 28);
  expectHeaderLength(0x50, 0x80, 28);  // プローブ応答 + Order
  // データ（24）、WDS（30）、QoS（26）、QoS + HTC（30）、QoS + WDS + HTC（36）
  expectHeaderLength(0x08, 0x01, 24);
  expectHeaderLength(0x08, 0x03, 30);
  expectHeaderLength(0x88, 0x01, 26);
  expectHeaderLength(0x88, 0x81, 30);
  expectHeaderLength(0x88, 0x83, 36);
  // Null（24）と QoS Null（26）
  expectHeaderLength(0x48, 0x01, 24);
  expectHeaderLength(0xC8, 0x01, 26);
  // QoS でないデータに Order が立っていても HT Control は付かない
  expectHeaderLength(0x08, 0x81, 24);
}

static void test_fp_control_subtypes() {
  for (uint8_t sub = 0; sub < 16; ++sub) {
    RawFrame f(controlFc0(sub), 0x00);
    f.buf[2] = 0x64;  // Duration 100µs
    const bool hasAddr2 = sub == 8 || sub == 9 || sub == 10 || sub == 11 || sub == 14 || sub == 15;
    const size_t need = hasAddr2 ? 16 : 10;
    expectHeaderLength(controlFc0(sub), 0x00, need);
    const FrameHeader h = parseFrameHeader(f.buf, need);
    TEST_ASSERT_EQUAL(static_cast<int>(FrameType::Control), static_cast<int>(h.type));
    TEST_ASSERT_EQUAL_UINT8(sub, h.subtype);
    TEST_ASSERT_EQUAL_PTR(f.buf + 4, h.addr1);
    if (hasAddr2) {
      TEST_ASSERT_EQUAL_PTR(f.buf + 10, h.addr2);
    } else {
      TEST_ASSERT_NULL(h.addr2);
    }
    TEST_ASSERT_NULL(h.addr3);
    // 予約として数えるのは BlockAck・RTS・CTS・ACK だけ（BlockAckReq・PS-Poll・CF-End は数えない）
    const bool reservation = sub == 9 || sub == 11 || sub == 12 || sub == 13;
    TEST_ASSERT_EQUAL_MESSAGE(reservation, isReservationFrame(h), "予約フレームの判定");
    TEST_ASSERT_FALSE(isPlainData(h));
  }
  // 制御フレームは Order・Retry・ToDS が立っていてもヘッダー長は変わらない
  const FrameHeader cts = parseFrameHeader(RawFrame(0xC4, 0x8B).buf, 10);
  TEST_ASSERT_TRUE(cts.valid);
  TEST_ASSERT_TRUE(cts.retry);
  TEST_ASSERT_TRUE(cts.toDs);
  TEST_ASSERT_TRUE(cts.fromDs);
  TEST_ASSERT_EQUAL(10, cts.headerLength);
}

static void test_fp_extension_type_is_invalid() {
  for (uint8_t sub = 0; sub < 16; ++sub) {
    const RawFrame f(static_cast<uint8_t>((sub << 4) | 0x0C), 0x00);
    const FrameHeader h = parseFrameHeader(f.buf, sizeof(f.buf));
    TEST_ASSERT_FALSE(h.valid);
    TEST_ASSERT_FALSE(isReservationFrame(h));
    TEST_ASSERT_FALSE(isPlainData(h));
  }
}

static void test_fp_duration_bits() {
  RawFrame f(0xD4, 0x00);  // ACK
  f.buf[2] = 0xFF;
  f.buf[3] = 0x7F;  // 32767µs：時間として読む最大
  FrameHeader h = parseFrameHeader(f.buf, 10);
  TEST_ASSERT_TRUE(h.durationValid);
  TEST_ASSERT_EQUAL_UINT16(32767, h.durationUs);
  TEST_ASSERT_TRUE(isReservationFrame(h));

  f.buf[2] = 0x00;
  f.buf[3] = 0x80;  // bit15 が立つと時間ではない
  h = parseFrameHeader(f.buf, 10);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_FALSE(h.durationValid);
  TEST_ASSERT_EQUAL_UINT16(0, h.durationUs);
  TEST_ASSERT_FALSE(isReservationFrame(h));

  f.buf[2] = 0xFF;
  f.buf[3] = 0xFF;
  h = parseFrameHeader(f.buf, 10);
  TEST_ASSERT_FALSE(h.durationValid);
  TEST_ASSERT_EQUAL_UINT16(0, h.durationUs);
}

static void test_fp_addresses_and_plain_data() {
  const RawFrame mgmt(0x80, 0x00);
  const FrameHeader m = parseFrameHeader(mgmt.buf, 24);
  TEST_ASSERT_EQUAL_PTR(mgmt.buf + 4, m.addr1);
  TEST_ASSERT_EQUAL_PTR(mgmt.buf + 10, m.addr2);
  TEST_ASSERT_EQUAL_PTR(mgmt.buf + 16, m.addr3);
  TEST_ASSERT_FALSE(isPlainData(m));

  TEST_ASSERT_TRUE(isPlainData(parseFrameHeader(RawFrame(0x08, 0x01).buf, 24)));    // Data
  TEST_ASSERT_FALSE(isPlainData(parseFrameHeader(RawFrame(0x48, 0x01).buf, 24)));   // Null
  TEST_ASSERT_FALSE(isPlainData(parseFrameHeader(RawFrame(0x88, 0x01).buf, 26)));   // QoS Data
  TEST_ASSERT_FALSE(isPlainData(parseFrameHeader(RawFrame(0x18, 0x01).buf, 24)));   // Data + CF-Ack
  TEST_ASSERT_FALSE(isPlainData(parseFrameHeader(RawFrame(0x08, 0x01).buf, 23)));   // 短い
}

static void test_fp_fcs_length_and_beacon_fc() {
  TEST_ASSERT_EQUAL(0, frameLengthWithoutFcs(0, 0));
  TEST_ASSERT_EQUAL(0, frameLengthWithoutFcs(3, 3));
  TEST_ASSERT_EQUAL(0, frameLengthWithoutFcs(4, 4));
  TEST_ASSERT_EQUAL(1, frameLengthWithoutFcs(5, 5));
  TEST_ASSERT_EQUAL(96, frameLengthWithoutFcs(100, 100));
  TEST_ASSERT_EQUAL(40, frameLengthWithoutFcs(100, 40));      // 途中まで：FCS は入っていない
  TEST_ASSERT_EQUAL(384, frameLengthWithoutFcs(1500, 384));
  TEST_ASSERT_EQUAL(99, frameLengthWithoutFcs(103, 103));
  TEST_ASSERT_EQUAL(0, frameLengthWithoutFcs(0, 10));        // ありえないが壊れない

  TEST_ASSERT_TRUE(isBeaconFrameControl(0x80));
  TEST_ASSERT_FALSE(isBeaconFrameControl(0x50));  // プローブ応答
  TEST_ASSERT_FALSE(isBeaconFrameControl(0x88));  // QoS Data
  TEST_ASSERT_FALSE(isBeaconFrameControl(0x84));  // BlockAckReq
  TEST_ASSERT_FALSE(isBeaconFrameControl(0x81));  // プロトコル版 1
}

// --- ie_parser ---

static void test_ie_header_only_and_cut_ie() {
  FrameBuilder f;
  f.beaconHeader(1, true);
  ApInfo ap;
  // 固定部だけ（IE なし）
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(0, ap.channel);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wep), static_cast<int>(ap.security));
  TEST_ASSERT_EQUAL_UINT8(1, ap.bssid[5]);
  // 固定部の 1 バイト手前で切れている
  TEST_ASSERT_FALSE(parseBeacon(f.buf, f.len - 1, ap));
  // IE の ID だけ（長さが無い）
  f.put(ie::kDsParameter);
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_UINT8(0, ap.channel);
  // 長さ 1 なのに値が無い
  f.put(1);
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_UINT8(0, ap.channel);
  f.put(7);
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_UINT8(7, ap.channel);
}

static void test_ie_ssid_lengths() {
  ApInfo ap;
  {
    FrameBuilder f;  // 長さ 0
    f.beaconHeader(1, false);
    f.ie(ie::kSsid, {});
    f.ie(ie::kDsParameter, {3});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL_STRING("", ap.ssid);
    TEST_ASSERT_EQUAL_UINT8(3, ap.channel);
  }
  {
    FrameBuilder f;  // 全部 0（隠し SSID）
    f.beaconHeader(1, false);
    f.ie(ie::kSsid, {0, 0, 0, 0, 0, 0, 0, 0});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL_STRING("", ap.ssid);
  }
  {
    FrameBuilder f;  // ちょうど 32 バイト
    f.beaconHeader(1, false);
    f.ssid("ABCDEFGHIJKLMNOPQRSTUVWXYZ012345");
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL(32, std::strlen(ap.ssid));
    TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTUVWXYZ012345", ap.ssid);
  }
  for (const uint8_t n : {33, 40, 255}) {  // 32 バイトを超える（規格外）：32 で切って、後ろの IE は読む
    FrameBuilder f;
    f.beaconHeader(1, false);
    f.put(ie::kSsid);
    f.put(n);
    for (uint8_t i = 0; i < n; ++i) f.put('B');
    f.ie(ie::kDsParameter, {9});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL(32, std::strlen(ap.ssid));
    TEST_ASSERT_EQUAL_UINT8(9, ap.channel);
  }
  {
    FrameBuilder f;  // 途中に 0（C 文字列としてはそこまで）
    f.beaconHeader(1, false);
    f.ie(ie::kSsid, {'A', 0, 'B'});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL_STRING("A", ap.ssid);
  }
}

static void test_ie_duplicates() {
  ApInfo ap;
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ssid("longname");
  f.ssid("ab");                  // 後の方が勝つ（前の残りが混ざらない）
  f.ie(ie::kSsid, {0, 0, 0});    // 隠し SSID は前の値を消さない
  f.ie(ie::kDsParameter, {1});
  f.ie(ie::kDsParameter, {11});  // 後の方が勝つ
  f.ie(ie::kBssLoad, {0x01, 0x00, 0x10, 0x00, 0x00});
  f.ie(ie::kBssLoad, {0x02, 0x00, 0x20, 0x00, 0x00});
  // RSN が 2 つ：PSK と SAE の両方を持つことになる
  f.ie(ie::kRsn, {0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00,
                  0x00, 0x0F, 0xAC, 0x02});
  f.ie(ie::kRsn, {0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00,
                  0x00, 0x0F, 0xAC, 0x08});
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("ab", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(11, ap.channel);
  TEST_ASSERT_EQUAL_UINT16(2, ap.bssLoadStations);
  TEST_ASSERT_EQUAL_UINT8(0x20, ap.bssLoadUtil);
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2Wpa3), static_cast<int>(ap.security));
}

static void test_ie_broken_bss_load_ht_he() {
  ApInfo ap;
  {
    FrameBuilder f;  // BSS Load が 4 バイト（短い）→ 無いものとする
    f.beaconHeader(1, false);
    f.ie(ie::kBssLoad, {0x05, 0x00, 0x80, 0x00});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_FALSE(ap.hasBssLoad);
  }
  {
    FrameBuilder f;  // BSS Load が長い（先頭 5 バイトを読む）、最大値
    f.beaconHeader(1, false);
    f.ie(ie::kBssLoad, {0xFF, 0xFF, 0xFF, 0x00, 0x00, 0xAA, 0xBB});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_TRUE(ap.hasBssLoad);
    TEST_ASSERT_EQUAL_UINT16(0xFFFF, ap.bssLoadStations);
    TEST_ASSERT_EQUAL_UINT8(255, ap.bssLoadUtil);
  }
  {
    FrameBuilder f;  // HT Operation が 0・1 バイト：幅は 20MHz のまま、primary も使わない
    f.beaconHeader(1, false);
    f.ie(ie::kHtOperation, {});
    f.ie(ie::kHtOperation, {6});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::None), static_cast<int>(ap.second));
    TEST_ASSERT_EQUAL_UINT8(0, ap.channel);
  }
  {
    FrameBuilder f;  // セカンダリの位置が予約値（2）→ 20MHz 扱い。DS が無ければ HT の primary
    f.beaconHeader(1, false);
    f.ie(ie::kHtOperation, {6, 0x06, 0, 0, 0, 0});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::None), static_cast<int>(ap.second));
    TEST_ASSERT_EQUAL_UINT8(6, ap.channel);
  }
  {
    FrameBuilder f;  // DS が長さ 0 → HT の primary を使う。DS が 0 でも同じ
    f.beaconHeader(1, false);
    f.ie(ie::kDsParameter, {});
    f.ie(ie::kHtOperation, {4, 0x05});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL_UINT8(4, ap.channel);
    TEST_ASSERT_EQUAL(static_cast<int>(SecondChannel::Above), static_cast<int>(ap.second));
  }
  {
    FrameBuilder f;  // 範囲外の ch もそのまま返す（収集側で捨てる）
    f.beaconHeader(1, false);
    f.ie(ie::kDsParameter, {14});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_EQUAL_UINT8(14, ap.channel);
  }
  {
    FrameBuilder f;  // 拡張 IE が空、HE Operation だけ → 11ax ではない
    f.beaconHeader(1, false);
    f.ie(ie::kExtension, {});
    f.ie(ie::kExtension, {ie::kExtHeOperation, 0, 0, 0});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_FALSE(ap.phyAx);
  }
  {
    FrameBuilder f;  // HE Capabilities は番号だけで判定
    f.beaconHeader(1, false);
    f.ie(ie::kExtension, {ie::kExtHeCapabilities});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_TRUE(ap.phyAx);
  }
  {
    FrameBuilder f;  // HT Capabilities は中身が無くても有りとする
    f.beaconHeader(1, false);
    f.ie(ie::kHtCapabilities, {});
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    TEST_ASSERT_TRUE(ap.phyN);
  }
}

static void test_ie_broken_rsn_and_vendor() {
  ApInfo ap;
  const auto parseWith = [&ap](std::initializer_list<uint8_t> rsn) {
    FrameBuilder f;
    f.beaconHeader(1, true);
    f.ie(ie::kRsn, rsn);
    TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
    return ap.security;
  };
  // RSN はあるが AKM が読めない → 不明
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Unknown), static_cast<int>(parseWith({})));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Unknown), static_cast<int>(parseWith({0x01, 0x00})));
  // pairwise の数が 0xFFFF（本体より大きい）
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Unknown),
                    static_cast<int>(parseWith({0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0xFF, 0xFF, 0x00,
                                                0x0F, 0xAC, 0x04})));
  // AKM の数が 0xFFFF でも、読めた分（PSK）だけ使う
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa2),
                    static_cast<int>(parseWith({0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00,
                                                0x0F, 0xAC, 0x04, 0xFF, 0xFF, 0x00, 0x0F, 0xAC, 0x02,
                                                0x00, 0x0F})));
  // IEEE 以外の OUI の AKM は数えない
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Unknown),
                    static_cast<int>(parseWith({0x01, 0x00, 0x00, 0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00,
                                                0x0F, 0xAC, 0x04, 0x01, 0x00, 0x00, 0x50, 0xF2, 0x02})));

  // ベンダー IE が 3 バイト（type が無い）→ WPA ではない
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ie(ie::kVendorSpecific, {0x00, 0x50, 0xF2});
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Open), static_cast<int>(ap.security));
  // ちょうど 4 バイト → WPA
  FrameBuilder g;
  g.beaconHeader(1, true);
  g.ie(ie::kVendorSpecific, {0x00, 0x50, 0xF2, 0x01});
  TEST_ASSERT_TRUE(parseBeacon(g.buf, g.len, ap));
  TEST_ASSERT_EQUAL(static_cast<int>(Security::Wpa), static_cast<int>(ap.security));
}

// 受信したフレームの末尾 4 バイト（FCS）は IE ではない。収集側は frameLengthWithoutFcs で除く
static void test_ie_fcs_handling() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.ssid("FCS");
  f.ie(ie::kDsParameter, {6});
  f.put({0x03, 0x01, 0x0B, 0x00});  // FCS がたまたま「DS ch11」に見える値
  const size_t whole = f.len;
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, frameLengthWithoutFcs(whole, whole), ap));
  TEST_ASSERT_EQUAL_UINT8(6, ap.channel);
  TEST_ASSERT_EQUAL_STRING("FCS", ap.ssid);

  // 途中までしかコピーできなかったフレーム：FCS は入っていないので、コピーした分を全部読む
  FrameBuilder g;
  g.beaconHeader(1, false);
  g.ie(ie::kDsParameter, {2});
  const size_t copied = g.len;
  g.ie(ie::kBssLoad, {0x01, 0x00, 0x10, 0x00, 0x00});
  TEST_ASSERT_TRUE(parseBeacon(g.buf, frameLengthWithoutFcs(g.len + 4, copied), ap));
  TEST_ASSERT_EQUAL_UINT8(2, ap.channel);
  TEST_ASSERT_FALSE(ap.hasBssLoad);

  // 4 バイト以下のフレームは長さ 0 になり、ビーコンとして読まない
  TEST_ASSERT_FALSE(parseBeacon(f.buf, frameLengthWithoutFcs(4, 4), ap));
}

static void test_ie_probe_response_and_order() {
  FrameBuilder f;
  f.put({0x50, 0x80, 0x00, 0x00});  // プローブ応答 + Order
  f.putMac(9);
  f.putMac(9);
  f.putMac(9);
  f.put({0x00, 0x00});
  f.put({0x00, 0x00, 0x00, 0x00});  // HT Control
  for (int i = 0; i < 12; ++i) f.put(0);
  f.ie(ie::kDsParameter, {13});
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_UINT8(13, ap.channel);
}

// 匿名化：長さが嘘の SSID でもバッファの外を書かない
static void test_anonymize_lying_ssid() {
  FrameBuilder f;
  f.beaconHeader(1, false);
  f.put({ie::kSsid, 200, 'a', 0, 'c'});
  const size_t len = f.len;
  f.buf[len] = 0x5A;  // 番兵
  TEST_ASSERT_TRUE(anonymizeBeacon(f.buf, len, 3));
  TEST_ASSERT_EQUAL_UINT8('x', f.buf[len - 3]);
  TEST_ASSERT_EQUAL_UINT8(0, f.buf[len - 2]);  // 0 は 0 のまま
  TEST_ASSERT_EQUAL_UINT8('x', f.buf[len - 1]);
  TEST_ASSERT_EQUAL_UINT8(0x5A, f.buf[len]);
  // 短すぎるものは何もしない
  TEST_ASSERT_FALSE(anonymizeBeacon(f.buf, 30, 3));
}

// --- airtime ---

static void test_airtime_all_legacy_rates() {
  const uint32_t kbps[16] = {1000,  2000,  5500,  11000, 0,     2000,  5500,  11000,
                             48000, 24000, 12000, 6000,  54000, 36000, 18000, 9000};
  for (uint8_t rate = 0; rate < 16; ++rate) {
    RxRate r;
    r.rate = rate;
    TEST_ASSERT_EQUAL_UINT32(kbps[rate], phyRateKbps(r));
    const bool b = rate <= 3 || (rate >= 5 && rate <= 7);
    TEST_ASSERT_EQUAL(b, is11bRate(r));
    uint32_t pre = 20;
    if (rate <= 3) pre = 192;
    if (rate >= 5 && rate <= 7) pre = 96;
    if (rate == 4) pre = 0;
    TEST_ASSERT_EQUAL_UINT32(pre, preambleUs(r));
    const uint32_t expected = kbps[rate] == 0 ? 0 : pre + (800000 + kbps[rate] - 1) / kbps[rate];
    TEST_ASSERT_EQUAL_UINT32(expected, airtimeUs(r, 100));
  }
  for (const uint8_t rate : {16, 31, 128, 255}) {
    RxRate r;
    r.rate = rate;
    TEST_ASSERT_EQUAL_UINT32(0, phyRateKbps(r));
    TEST_ASSERT_EQUAL_UINT32(0, preambleUs(r));
    TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(r, 100));
    TEST_ASSERT_FALSE(is11bRate(r));
  }
}

static void test_airtime_all_ht_rates() {
  const uint32_t ht20[8] = {6500, 13000, 19500, 26000, 39000, 52000, 58500, 65000};
  const uint32_t ht40[8] = {13500, 27000, 40500, 54000, 81000, 108000, 121500, 135000};
  for (uint8_t mcs = 0; mcs < 8; ++mcs) {
    for (int w = 0; w < 2; ++w) {
      for (int g = 0; g < 2; ++g) {
        RxRate r;
        r.sigMode = 1;
        r.rate = 0;  // 11b の番号が入っていても HT として扱う
        r.mcs = mcs;
        r.cwb40 = w == 1;
        r.sgi = g == 1;
        const uint32_t base = r.cwb40 ? ht40[mcs] : ht20[mcs];
        const uint32_t k = r.sgi ? base * 10 / 9 : base;
        TEST_ASSERT_EQUAL_UINT32(k, phyRateKbps(r));
        TEST_ASSERT_FALSE(is11bRate(r));
        TEST_ASSERT_EQUAL_UINT32(36, preambleUs(r));
        TEST_ASSERT_EQUAL_UINT32(36 + (12000000u + k - 1) / k, airtimeUs(r, 1500));
      }
    }
  }
  for (const uint8_t mcs : {8, 15, 31, 255}) {
    RxRate r;
    r.sigMode = 1;
    r.mcs = mcs;
    TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(r, 1500));
  }
  for (const uint8_t mode : {2, 3, 255}) {
    RxRate r;
    r.sigMode = mode;
    TEST_ASSERT_EQUAL_UINT32(0, phyRateKbps(r));
    TEST_ASSERT_EQUAL_UINT32(0, airtimeUs(r, 100));
    TEST_ASSERT_FALSE(is11bRate(r));
  }
}

static void test_airtime_zero_and_huge_lengths() {
  RxRate b1;  // 1Mbps 長プリアンブル
  TEST_ASSERT_EQUAL_UINT32(192, airtimeUs(b1, 0));  // 長さ 0 はプリアンブルだけ
  RxRate g54;
  g54.rate = 0x0C;
  TEST_ASSERT_EQUAL_UINT32(20, airtimeUs(g54, 0));
  RxRate n7;
  n7.sigMode = 1;
  n7.mcs = 7;
  n7.cwb40 = true;
  n7.sgi = true;
  TEST_ASSERT_EQUAL_UINT32(36, airtimeUs(n7, 0));
  // 1 バイト：切り上げ
  TEST_ASSERT_EQUAL_UINT32(192 + 8, airtimeUs(b1, 1));
  TEST_ASSERT_EQUAL_UINT32(36 + 1, airtimeUs(n7, 1));
  // 受信長の最大（sig_len は 12 ビット）と uint16 の最大
  TEST_ASSERT_EQUAL_UINT32(192 + 4095 * 8, airtimeUs(b1, 4095));
  TEST_ASSERT_EQUAL_UINT32(192 + 65535u * 8, airtimeUs(b1, 65535));
  TEST_ASSERT_EQUAL_UINT32(36 + 3496, airtimeUs(n7, 65535));  // 65535×8000/150000 = 3495.2
}

void runHardeningParserTests() {
  RUN_TEST(test_fp_zero_one_and_partial_lengths);
  RUN_TEST(test_fp_control_subtypes);
  RUN_TEST(test_fp_extension_type_is_invalid);
  RUN_TEST(test_fp_duration_bits);
  RUN_TEST(test_fp_addresses_and_plain_data);
  RUN_TEST(test_fp_fcs_length_and_beacon_fc);
  RUN_TEST(test_ie_header_only_and_cut_ie);
  RUN_TEST(test_ie_ssid_lengths);
  RUN_TEST(test_ie_duplicates);
  RUN_TEST(test_ie_broken_bss_load_ht_he);
  RUN_TEST(test_ie_broken_rsn_and_vendor);
  RUN_TEST(test_ie_fcs_handling);
  RUN_TEST(test_ie_probe_response_and_order);
  RUN_TEST(test_anonymize_lying_ssid);
  RUN_TEST(test_airtime_all_legacy_rates);
  RUN_TEST(test_airtime_all_ht_rates);
  RUN_TEST(test_airtime_zero_and_huge_lengths);
}
