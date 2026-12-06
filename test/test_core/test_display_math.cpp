#include <unity.h>

#include "core/display_math.h"

using namespace airscope;

static void test_step_dwell() {
  TEST_ASSERT_EQUAL_UINT32(500, stepDwellMs(250, 1));
  TEST_ASSERT_EQUAL_UINT32(100, stepDwellMs(250, -1));
  TEST_ASSERT_EQUAL_UINT32(1000, stepDwellMs(1000, 1));  // 端で止まる
  TEST_ASSERT_EQUAL_UINT32(100, stepDwellMs(100, -1));
  TEST_ASSERT_EQUAL_UINT32(500, stepDwellMs(300, 0));    // 選択肢に無い値は上の選択肢へ
  TEST_ASSERT_EQUAL_UINT32(1000, stepDwellMs(300, 1));
  TEST_ASSERT_EQUAL_UINT32(1000, stepDwellMs(5000, 0));
}

static void test_nice_scale() {
  TEST_ASSERT_EQUAL_UINT32(50, niceScaleMax(0.0f, 50));
  TEST_ASSERT_EQUAL_UINT32(50, niceScaleMax(50.0f, 50));
  TEST_ASSERT_EQUAL_UINT32(100, niceScaleMax(51.0f, 50));
  TEST_ASSERT_EQUAL_UINT32(200, niceScaleMax(120.0f, 50));
  TEST_ASSERT_EQUAL_UINT32(500, niceScaleMax(201.0f, 50));
  TEST_ASSERT_EQUAL_UINT32(2000, niceScaleMax(1500.0f, 50));
}

static void test_format_compact() {
  char buf[8];
  formatCompact(0.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("0", buf);
  formatCompact(42.4f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("42", buf);
  formatCompact(999.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("999", buf);
  formatCompact(1234.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("1.2k", buf);
  formatCompact(9940.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("9.9k", buf);
  formatCompact(9960.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("10k", buf);
  formatCompact(123456.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("123k", buf);
  formatCompact(-5.0f, buf, sizeof(buf));
  TEST_ASSERT_EQUAL_STRING("0", buf);
}

void runDisplayMathTests() {
  RUN_TEST(test_step_dwell);
  RUN_TEST(test_nice_scale);
  RUN_TEST(test_format_compact);
}
