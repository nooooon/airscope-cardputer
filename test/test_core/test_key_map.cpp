#include <unity.h>

#include "core/key_map.h"

using airscope::KeyAction;
using airscope::mapKey;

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

static void test_finder_and_ble() {
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Finder), static_cast<int>(mapKey('f').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Ble), static_cast<int>(mapKey('b').action));
  // 大文字（Shift）は割り当てない
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('F').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('B').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Finder),
                    static_cast<int>(airscope::mapKeyPress('f', 0, false).action));
}

static void test_help() {
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Help), static_cast<int>(mapKey('h').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey('H').action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Help),
                    static_cast<int>(airscope::mapKeyPress('h', 0, false).action));
  // Fn を押しながらの h は使わない
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None),
                    static_cast<int>(airscope::mapKeyPress('h', 'h', true).action));
}

static void test_other_keys_are_none() {
  // s（SD ログ）は外したので割り当てない
  const char keys[] = {'a', 's', 'Q', '\n', '\0', '-'};
  for (char c : keys) {
    TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKey(c).action));
  }
}

static void test_key_bit_range() {
  TEST_ASSERT_TRUE(airscope::keyBit(0, 0) != 0);
  TEST_ASSERT_TRUE(airscope::keyBit(3, 13) != 0);
  TEST_ASSERT_TRUE(airscope::keyBit(0, 1) != airscope::keyBit(1, 0));
  TEST_ASSERT_TRUE(airscope::keyBit(4, 0) == 0);
  TEST_ASSERT_TRUE(airscope::keyBit(0, 14) == 0);
  TEST_ASSERT_TRUE(airscope::keyBit(-1, 0) == 0);
}

static void test_newly_pressed_only_reports_new_keys() {
  using airscope::keyBit;
  using airscope::newlyPressed;
  const auto a = keyBit(0, 2);
  const auto b = keyBit(0, 3);
  // A を押す → A
  TEST_ASSERT_TRUE(newlyPressed(0, a) == a);
  // A を押したまま B を押す → B だけ
  TEST_ASSERT_TRUE(newlyPressed(a, a | b) == b);
  // B を離す → 何もなし（A を再送しない）
  TEST_ASSERT_TRUE(newlyPressed(a | b, a) == 0);
  // 1 フレームの間に A を離して B を押す → B（キーの数は同じでも落とさない）
  TEST_ASSERT_TRUE(newlyPressed(a, b) == b);
}

// 20ms ごとに見たキーの並びを入れて、押下と数えた回数を返す
static int countPresses(airscope::KeyDebouncer& d, airscope::KeyMask key, const char* samples) {
  int n = 0;
  for (const char* p = samples; *p != '\0'; ++p) {
    if ((d.update(*p == '1' ? key : 0) & key) != 0) ++n;
  }
  return n;
}

static void test_debouncer_ignores_chatter() {
  using airscope::KeyDebouncer;
  const auto a = airscope::keyBit(0, 2);
  // ふつうの押下：1 回
  KeyDebouncer d;
  TEST_ASSERT_EQUAL(1, countPresses(d, a, "0011110000"));
  // 離すときのばたつき（離す→押す→離す）：数えない
  d = KeyDebouncer{};
  TEST_ASSERT_EQUAL(1, countPresses(d, a, "001111010100"));
  // 押すときのばたつき（押す→離す→押す）：数えない
  d = KeyDebouncer{};
  TEST_ASSERT_EQUAL(1, countPresses(d, a, "0010111100"));
  // 速い連打（押す 40ms、離す 40ms）：全部数える
  d = KeyDebouncer{};
  TEST_ASSERT_EQUAL(5, countPresses(d, a, "0011001100110011001100"));
  // 起動時から押したまま：一度離すまで数えない
  d = KeyDebouncer{};
  TEST_ASSERT_EQUAL(1, countPresses(d, a, "1111001100"));
}

static void test_debouncer_per_key() {
  using airscope::keyBit;
  airscope::KeyDebouncer d;
  const auto a = keyBit(0, 2);
  const auto b = keyBit(0, 3);
  d.update(0);
  d.update(0);
  TEST_ASSERT_TRUE(d.update(a) == a);
  // A を押したまま B を押す → B だけ。B を離しても A を再送しない
  TEST_ASSERT_TRUE(d.update(a | b) == b);
  TEST_ASSERT_TRUE(d.update(a) == 0);
  // A を離すと同時に、20ms 前に離した B を押し直す → B は受け付けない（2 回続けて離れていない）
  TEST_ASSERT_TRUE(d.update(b) == 0);
  d.update(0);
  d.update(0);
  TEST_ASSERT_TRUE(d.update(a | b) == (a | b));
}

static void test_map_key_press() {
  using airscope::mapKeyPress;
  // Fn なし：文字キーと Enter
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::SwitchScreen), static_cast<int>(mapKeyPress('3', 0x3C, false).action));
  TEST_ASSERT_EQUAL_UINT8(2, mapKeyPress('3', 0x3C, false).screenIndex);
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Up), static_cast<int>(mapKeyPress(';', airscope::kKeyCodeUp, false).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Enter), static_cast<int>(mapKeyPress(airscope::kKeyCodeEnter, 0, false).action));
  // 特殊キー（Tab 0x2B、Backspace 0x2A、Shift 0x81、Fn 0xFF）は何もしない
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKeyPress(0x2B, 0, false).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKeyPress(0x2A, 0, false).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKeyPress(0x81, 0, false).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKeyPress(0xFF, 0xFF, false).action));
  // Fn あり：矢印と ESC。Fn+数字（F キー）は何もしない
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Down), static_cast<int>(mapKeyPress('.', airscope::kKeyCodeDown, true).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Left), static_cast<int>(mapKeyPress(',', airscope::kKeyCodeLeft, true).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Right), static_cast<int>(mapKeyPress('/', airscope::kKeyCodeRight, true).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::Back), static_cast<int>(mapKeyPress('`', airscope::kKeyCodeEscape, true).action));
  TEST_ASSERT_EQUAL(static_cast<int>(KeyAction::None), static_cast<int>(mapKeyPress('1', 0x3A, true).action));
}

void runKeyMapTests() {
  RUN_TEST(test_key_bit_range);
  RUN_TEST(test_newly_pressed_only_reports_new_keys);
  RUN_TEST(test_debouncer_ignores_chatter);
  RUN_TEST(test_debouncer_per_key);
  RUN_TEST(test_map_key_press);
  RUN_TEST(test_number_keys_switch_screens);
  RUN_TEST(test_unassigned_number_keys);
  RUN_TEST(test_cursor_keys);
  RUN_TEST(test_back_and_pause);
  RUN_TEST(test_finder_and_ble);
  RUN_TEST(test_help);
  RUN_TEST(test_other_keys_are_none);
}
