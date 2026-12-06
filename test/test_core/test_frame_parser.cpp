#include <unity.h>

#include "core/frame_parser.h"
#include "core/ie_parser.h"
#include "frame_builder.h"

using namespace airscope;

static void test_beacon_header() {
  FrameBuilder f;
  f.beaconHeader(7, false);
  const FrameHeader h = parseFrameHeader(f.buf, f.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL(static_cast<int>(FrameType::Management), static_cast<int>(h.type));
  TEST_ASSERT_EQUAL_UINT8(subtype::kBeacon, h.subtype);
  TEST_ASSERT_EQUAL(24, h.headerLength);
  TEST_ASSERT_EQUAL_UINT8(7, h.addr3[5]);
  TEST_ASSERT_TRUE(isBeaconFrameControl(f.buf[0]));
}

static void test_qos_data_with_retry() {
  FrameBuilder f;
  f.put({0x88, 0x09, 0x2C, 0x00});  // QoS Data、ToDS + Retry、Duration 44µs
  f.putMac(1);
  f.putMac(2);
  f.putMac(3);
  f.put({0x00, 0x00, 0x00, 0x00});  // Sequence + QoS Control
  const FrameHeader h = parseFrameHeader(f.buf, f.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL(static_cast<int>(FrameType::Data), static_cast<int>(h.type));
  TEST_ASSERT_TRUE(h.retry);
  TEST_ASSERT_TRUE(h.toDs);
  TEST_ASSERT_FALSE(h.fromDs);
  TEST_ASSERT_EQUAL_UINT16(44, h.durationUs);
  TEST_ASSERT_EQUAL(26, h.headerLength);
  TEST_ASSERT_FALSE(isReservationFrame(h));
}

static void test_data_without_retry_and_wds() {
  FrameBuilder f;
  f.put({0x08, 0x03, 0x00, 0x00});  // Data、ToDS + FromDS（アドレス 4 つ）
  for (uint8_t i = 1; i <= 4; ++i) f.putMac(i);
  f.put({0x00, 0x00});
  // アドレス 4 の途中で切れていると不正
  TEST_ASSERT_FALSE(parseFrameHeader(f.buf, 26).valid);
  const FrameHeader h = parseFrameHeader(f.buf, 30);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_FALSE(h.retry);
  TEST_ASSERT_EQUAL(30, h.headerLength);
}

static void test_control_frames() {
  FrameBuilder ack;
  ack.put({0xD4, 0x00, 0x00, 0x00});  // ACK、Duration 0
  ack.putMac(1);
  FrameHeader h = parseFrameHeader(ack.buf, ack.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL_UINT8(subtype::kAck, h.subtype);
  TEST_ASSERT_NULL(h.addr2);
  TEST_ASSERT_TRUE(isReservationFrame(h));

  FrameBuilder rts;
  rts.put({0xB4, 0x00, 0xF4, 0x01});  // RTS、Duration 500µs
  rts.putMac(1);
  rts.putMac(2);
  h = parseFrameHeader(rts.buf, rts.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL_UINT8(subtype::kRts, h.subtype);
  TEST_ASSERT_EQUAL_UINT16(500, h.durationUs);
  TEST_ASSERT_NOT_NULL(h.addr2);
  TEST_ASSERT_TRUE(isReservationFrame(h));
  TEST_ASSERT_FALSE(parseFrameHeader(rts.buf, 12).valid);  // addr2 の途中で切れている

  FrameBuilder cts;
  cts.put({0xC4, 0x00, 0xE8, 0x03});  // CTS、Duration 1000µs
  cts.putMac(1);
  h = parseFrameHeader(cts.buf, cts.len);
  TEST_ASSERT_EQUAL_UINT8(subtype::kCts, h.subtype);
  TEST_ASSERT_EQUAL_UINT16(1000, h.durationUs);

  FrameBuilder ba;
  ba.put({0x94, 0x00, 0x00, 0x00});  // BlockAck
  ba.putMac(1);
  ba.putMac(2);
  h = parseFrameHeader(ba.buf, ba.len);
  TEST_ASSERT_EQUAL_UINT8(subtype::kBlockAck, h.subtype);
  TEST_ASSERT_TRUE(isReservationFrame(h));

  FrameBuilder pspoll;
  pspoll.put({0xA4, 0x00, 0x01, 0xC0});  // PS-Poll、AID（bit15/14 が立つ）
  pspoll.putMac(1);
  pspoll.putMac(2);
  h = parseFrameHeader(pspoll.buf, pspoll.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_FALSE(h.durationValid);
  TEST_ASSERT_FALSE(isReservationFrame(h));
}

// Order ビットが立った管理フレーム・QoS データには HT Control（4 バイト）が付く
static void test_order_bit_adds_ht_control() {
  FrameBuilder f;
  f.put({0x80, 0x80, 0x00, 0x00});  // ビーコン、Order
  f.putBroadcast();
  f.putMac(5);
  f.putMac(5);
  f.put({0x10, 0x00});              // Sequence
  f.put({0x00, 0x00, 0x00, 0x00});  // HT Control
  f.put({0, 0, 0, 0, 0, 0, 0, 0});  // Timestamp
  f.put({0x64, 0x00});              // Beacon Interval
  f.put({0x01, 0x04});              // Capability
  f.ssid("Order-AP");
  f.ie(3, {4});
  const FrameHeader h = parseFrameHeader(f.buf, f.len);
  TEST_ASSERT_TRUE(h.valid);
  TEST_ASSERT_EQUAL(28, h.headerLength);
  ApInfo ap;
  TEST_ASSERT_TRUE(parseBeacon(f.buf, f.len, ap));
  TEST_ASSERT_EQUAL_STRING("Order-AP", ap.ssid);
  TEST_ASSERT_EQUAL_UINT8(4, ap.channel);

  FrameBuilder q;
  q.put({0x88, 0x81, 0x00, 0x00});  // QoS Data、ToDS + Order
  q.putMac(1);
  q.putMac(2);
  q.putMac(3);
  q.put({0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});  // Sequence + QoS + HT Control
  TEST_ASSERT_EQUAL(30, parseFrameHeader(q.buf, q.len).headerLength);

  FrameBuilder d;
  d.put({0x08, 0x81, 0x00, 0x00});  // QoS でないデータ + Order：HT Control は付かない
  d.putMac(1);
  d.putMac(2);
  d.putMac(3);
  d.put({0x00, 0x00});
  TEST_ASSERT_EQUAL(24, parseFrameHeader(d.buf, d.len).headerLength);
}

static void test_too_short() {
  const uint8_t tiny[] = {0x80, 0x00, 0x00};
  TEST_ASSERT_FALSE(parseFrameHeader(tiny, sizeof(tiny)).valid);
  TEST_ASSERT_FALSE(parseFrameHeader(nullptr, 100).valid);
  FrameBuilder f;
  f.beaconHeader(1, false);
  TEST_ASSERT_FALSE(parseFrameHeader(f.buf, 20).valid);  // 管理フレームは 24 バイト必要
}

void runFrameParserTests() {
  RUN_TEST(test_beacon_header);
  RUN_TEST(test_qos_data_with_retry);
  RUN_TEST(test_data_without_retry_and_wds);
  RUN_TEST(test_control_frames);
  RUN_TEST(test_order_bit_adds_ht_control);
  RUN_TEST(test_too_short);
}
