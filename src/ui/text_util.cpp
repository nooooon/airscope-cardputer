#include "text_util.h"

#include <cstring>

namespace airscope {

namespace {

// UTF-8 の 1 文字のバイト数
size_t charLength(unsigned char lead) {
  if (lead < 0x80) return 1;
  if ((lead & 0xE0) == 0xC0) return 2;
  if ((lead & 0xF0) == 0xE0) return 3;
  if ((lead & 0xF8) == 0xF0) return 4;
  return 1;
}

}  // namespace

void fitText(M5Canvas& canvas, const char* text, int maxWidth, char* out, size_t outSize) {
  if (outSize == 0) return;
  std::strncpy(out, text, outSize - 1);
  out[outSize - 1] = '\0';
  if (canvas.textWidth(out) <= maxWidth) return;

  const int ellipsisWidth = canvas.textWidth("..");
  size_t len = 0;
  const size_t total = std::strlen(out);
  while (len < total) {
    const size_t next = len + charLength(static_cast<unsigned char>(out[len]));
    if (next > total) break;
    const char saved = out[next];
    out[next] = '\0';
    const int w = canvas.textWidth(out);
    out[next] = saved;
    if (w + ellipsisWidth > maxWidth) break;
    len = next;
  }
  if (len + 3 > outSize) len = outSize - 3;
  out[len] = '.';
  out[len + 1] = '.';
  out[len + 2] = '\0';
}

}  // namespace airscope
