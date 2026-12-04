#include <unity.h>

#include "core/key_map.h"

using airscope::KeyAction;
using airscope::mapKey;

void setUp() {}
void tearDown() {}

static void test_number_keys_switch_screens() {
  for (char c = '1'; c <= '7'; ++c) {
    auto ev = mapKey(c);
    TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::SwitchScreen), static_cast<int>(ev.action));
    TEST_ASSERT_EQUAL_UINT8(c - '1', ev.screenIndex);
  }
}

static void test_unassigned_number_keys() {
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('0').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('8').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('9').action));
}

static void test_cursor_keys() {
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Up), static_cast<int>(mapKey(';').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Down), static_cast<int>(mapKey('.').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Left), static_cast<int>(mapKey(',').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Right), static_cast<int>(mapKey('/').action));
}

static void test_back_and_pause() {
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Back), static_cast<int>(mapKey('`').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::TogglePause), static_cast<int>(mapKey(' ').action));
}

static void test_other_keys_are_none() {
  // P4 のキー（b, s, f）はまだ割り当てない
  const char keys[] = {'a', 'b', 's', 'f', 'Q', '\n', '\0', '-'};
  for (char c : keys) {
    TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey(c).action));
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_number_keys_switch_screens);
  RUN_TEST(test_unassigned_number_keys);
  RUN_TEST(test_cursor_keys);
  RUN_TEST(test_back_and_pause);
  RUN_TEST(test_other_keys_are_none);
  return UNITY_END();
}
