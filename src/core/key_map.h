#pragma once
// キー入力（文字）を操作に変換する純粋関数。
// ハード非依存（Arduino のヘッダーを include しない）。

#include <cstdint>

namespace airscope {

enum class KeyAction : uint8_t {
  None,
  SwitchScreen,  // screenIndex に切り替え先（0 始まり）
  Up,
  Down,
  Left,
  Right,
  Enter,
  Back,
  TogglePause,
};

struct KeyEvent {
  KeyAction action = KeyAction::None;
  uint8_t screenIndex = 0;  // action == SwitchScreen のときだけ有効
};

// 数字キーで切り替えられる画面の数（1〜7）
constexpr uint8_t kNumberKeyScreenCount = 7;

// キーボードの文字 1 つを操作に変換する。
// Enter は文字として来ないので、呼び出し側でフラグから KeyAction::Enter を作る。
KeyEvent mapKey(char c);

}  // namespace airscope
