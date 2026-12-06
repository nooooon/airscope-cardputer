#include <unity.h>

#include "collect/RingBuffer.h"

using airscope::RingBuffer;

static void test_empty_and_full() {
  static RingBuffer<int, 4> ring;
  TEST_ASSERT_NULL(ring.front());
  for (int i = 0; i < 4; ++i) {
    int* slot = ring.acquire();
    TEST_ASSERT_NOT_NULL(slot);
    *slot = i;
    ring.commit();
  }
  TEST_ASSERT_EQUAL(4, ring.size());
  TEST_ASSERT_NULL(ring.acquire());  // 満杯
  TEST_ASSERT_EQUAL_UINT32(1, ring.dropped());
  for (int i = 0; i < 4; ++i) {
    const int* v = ring.front();
    TEST_ASSERT_NOT_NULL(v);
    TEST_ASSERT_EQUAL(i, *v);
    ring.pop();
  }
  TEST_ASSERT_NULL(ring.front());
}

static void test_wraps_around() {
  static RingBuffer<int, 4> ring;
  for (int i = 0; i < 10; ++i) {
    *ring.acquire() = i;
    ring.commit();
    TEST_ASSERT_EQUAL(i, *ring.front());
    ring.pop();
  }
  TEST_ASSERT_EQUAL(0, ring.size());
  TEST_ASSERT_EQUAL_UINT32(0, ring.dropped());
}

static void test_discard_all() {
  static RingBuffer<int, 8> ring;
  for (int i = 0; i < 5; ++i) {
    *ring.acquire() = i;
    ring.commit();
  }
  ring.discardAll();
  TEST_ASSERT_NULL(ring.front());
  *ring.acquire() = 42;
  ring.commit();
  TEST_ASSERT_EQUAL(42, *ring.front());
}

void runRingBufferTests() {
  RUN_TEST(test_empty_and_full);
  RUN_TEST(test_wraps_around);
  RUN_TEST(test_discard_all);
}
