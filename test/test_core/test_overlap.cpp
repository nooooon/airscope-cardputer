#include <unity.h>

#include "core/overlap.h"

using namespace airscope;

static void test_span_20mhz() {
  auto s = apSpan(6, SecondChannel::None);
  TEST_ASSERT_EQUAL_FLOAT(6.0f, s.center);
  TEST_ASSERT_EQUAL_FLOAT(2.0f, s.halfWidth);
}

static void test_span_40mhz() {
  auto above = apSpan(1, SecondChannel::Above);
  TEST_ASSERT_EQUAL_FLOAT(3.0f, above.center);
  TEST_ASSERT_EQUAL_FLOAT(4.0f, above.halfWidth);
  auto below = apSpan(11, SecondChannel::Below);
  TEST_ASSERT_EQUAL_FLOAT(9.0f, below.center);
  TEST_ASSERT_EQUAL_FLOAT(4.0f, below.halfWidth);
}

void runOverlapTests() {
  RUN_TEST(test_span_20mhz);
  RUN_TEST(test_span_40mhz);
}
