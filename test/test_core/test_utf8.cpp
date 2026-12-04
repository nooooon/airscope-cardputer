#include <unity.h>

#include "core/utf8.h"

using namespace airscope;

static void test_char_length() {
  TEST_ASSERT_EQUAL(1, utf8CharLength('A'));
  TEST_ASSERT_EQUAL(2, utf8CharLength(0xC3));  // é など
  TEST_ASSERT_EQUAL(3, utf8CharLength(0xE3));  // ひらがな・カタカナ
  TEST_ASSERT_EQUAL(4, utf8CharLength(0xF0));  // 絵文字
  TEST_ASSERT_EQUAL(1, utf8CharLength(0x80));  // 続きのバイト（不正な先頭）
}

static void test_floor_does_not_split_characters() {
  const char* text = "AB\xE3\x81\x82\xE3\x81\x84";  // "ABあい"（2 + 3 + 3 バイト）
  TEST_ASSERT_EQUAL(8, utf8Floor(text, 100));
  TEST_ASSERT_EQUAL(8, utf8Floor(text, 8));
  TEST_ASSERT_EQUAL(5, utf8Floor(text, 7));  // "い" の途中では切らない
  TEST_ASSERT_EQUAL(5, utf8Floor(text, 5));
  TEST_ASSERT_EQUAL(2, utf8Floor(text, 4));
  TEST_ASSERT_EQUAL(0, utf8Floor(text, 0));
}

static void test_floor_stops_at_broken_tail() {
  const char* broken = "A\xE3\x81";  // 3 バイト文字が途中で終わっている
  TEST_ASSERT_EQUAL(1, utf8Floor(broken, 10));
  TEST_ASSERT_EQUAL(0, utf8Floor("", 10));
}

void runUtf8Tests() {
  RUN_TEST(test_char_length);
  RUN_TEST(test_floor_does_not_split_characters);
  RUN_TEST(test_floor_stops_at_broken_tail);
}
