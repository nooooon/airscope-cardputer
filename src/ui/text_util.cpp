#include "text_util.h"

#include <cstring>

#include "core/utf8.h"
#include "ui/theme.h"

namespace airscope {

void fitText(M5Canvas& canvas, const char* text, int maxWidth, char* out, size_t outSize) {
  static constexpr char kEllipsis[] = "..";
  static constexpr size_t kEllipsisLen = sizeof(kEllipsis) - 1;
  if (outSize == 0) return;
  out[0] = '\0';
  if (outSize <= kEllipsisLen) return;  // ".." も入らない

  // まず、バッファに入る範囲で文字の途中で切れないようにコピーする
  const size_t whole = std::strlen(text);
  size_t len = utf8Floor(text, outSize - 1);
  std::memcpy(out, text, len);
  out[len] = '\0';
  if (len == whole && canvas.textWidth(out) <= maxWidth) return;

  // 収まらない：".." を付けて、幅とバッファの両方に収まるところまで文字単位で縮める
  const int ellipsisWidth = canvas.textWidth(kEllipsis);
  const size_t byteLimit = outSize - 1 - kEllipsisLen;
  size_t keep = 0;
  while (keep < len) {
    const size_t next = keep + utf8CharLength(static_cast<unsigned char>(out[keep]));
    if (next > len || next > byteLimit) break;
    const char saved = out[next];
    out[next] = '\0';
    const int w = canvas.textWidth(out);
    out[next] = saved;
    if (w + ellipsisWidth > maxWidth) break;
    keep = next;
  }
  std::memcpy(out + keep, kEllipsis, kEllipsisLen + 1);
}

bool drawSnifferNotice(M5Canvas& canvas, int top, const Snapshot& data) {
  const char* message = nullptr;
  if (!data.sniffer) {
    message = "スキャン方式では計測しません";
  } else if (data.currentChannel == 0) {
    message = "計測を始めています…";
  }
  if (message == nullptr) return false;
  canvas.setFont(theme::fontJa());
  canvas.setTextDatum(middle_center);
  canvas.setTextColor(theme::kTextDim);
  canvas.drawString(message, theme::kScreenWidth / 2, (top + theme::kScreenHeight) / 2);
  return true;
}

}  // namespace airscope
