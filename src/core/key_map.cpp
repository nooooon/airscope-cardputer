#include "key_map.h"

namespace airscope {

KeyEvent mapKey(char c) {
  KeyEvent ev;
  if (c >= '1' && c < static_cast<char>('1' + kNumberKeyScreenCount)) {
    ev.action = KeyAction::SwitchScreen;
    ev.screenIndex = static_cast<uint8_t>(c - '1');
    return ev;
  }
  switch (c) {
    case ';': ev.action = KeyAction::Up; break;
    case '.': ev.action = KeyAction::Down; break;
    case ',': ev.action = KeyAction::Left; break;
    case '/': ev.action = KeyAction::Right; break;
    case '`': ev.action = KeyAction::Back; break;
    case ' ': ev.action = KeyAction::TogglePause; break;
    case 'f': ev.action = KeyAction::Finder; break;
    case 'b': ev.action = KeyAction::Ble; break;
    case 'h': ev.action = KeyAction::Help; break;
    default: break;
  }
  return ev;
}

KeyMask keyBit(int row, int col) {
  if (row < 0 || row >= kKeyRows || col < 0 || col >= kKeyColumns) return 0;
  return KeyMask{1} << (row * kKeyColumns + col);
}

KeyEvent mapKeyPress(uint8_t normal, uint8_t fnLayer, bool fnHeld) {
  KeyEvent ev;
  if (fnHeld) {
    switch (fnLayer) {
      case kKeyCodeUp: ev.action = KeyAction::Up; break;
      case kKeyCodeDown: ev.action = KeyAction::Down; break;
      case kKeyCodeLeft: ev.action = KeyAction::Left; break;
      case kKeyCodeRight: ev.action = KeyAction::Right; break;
      case kKeyCodeEscape: ev.action = KeyAction::Back; break;
      default: break;  // Fn+数字（F1〜）などは使わない
    }
    return ev;
  }
  if (normal == kKeyCodeEnter) {
    ev.action = KeyAction::Enter;
    return ev;
  }
  // 特殊キー（Tab、Backspace、修飾キー）のコードは mapKey で None になる
  return mapKey(static_cast<char>(normal));
}

}  // namespace airscope
