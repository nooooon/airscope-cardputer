#pragma once
// UTF-8 の文字の区切りを扱う関数（SSID の切り詰めに使う）。

#include <cstddef>

namespace airscope {

// 先頭バイトから、その文字のバイト数（1〜4）を返す。不正なバイトは 1。
size_t utf8CharLength(unsigned char lead);

// text（NUL 終端）の先頭から maxBytes 以内で、文字の途中で切れない最大のバイト数。
size_t utf8Floor(const char* text, size_t maxBytes);

}  // namespace airscope
