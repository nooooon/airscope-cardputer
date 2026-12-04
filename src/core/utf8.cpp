#include "utf8.h"

namespace airscope {

size_t utf8CharLength(unsigned char lead) {
  if (lead < 0x80) return 1;
  if ((lead & 0xE0) == 0xC0) return 2;
  if ((lead & 0xF0) == 0xE0) return 3;
  if ((lead & 0xF8) == 0xF0) return 4;
  return 1;
}

size_t utf8Floor(const char* text, size_t maxBytes) {
  size_t len = 0;
  while (text[len] != '\0') {
    const size_t next = len + utf8CharLength(static_cast<unsigned char>(text[len]));
    if (next > maxBytes) break;
    // 途中に NUL がある（文字が途中で終わっている）ときは、そこまでにする
    bool truncated = false;
    for (size_t i = len + 1; i < next; ++i) {
      if (text[i] == '\0') {
        truncated = true;
        break;
      }
    }
    if (truncated) break;
    len = next;
  }
  return len;
}

}  // namespace airscope
