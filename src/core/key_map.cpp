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
    default: break;
  }
  return ev;
}

}  // namespace airscope
