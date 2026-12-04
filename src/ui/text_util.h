#pragma once
// 描画用の文字列ユーティリティ。

#include <M5GFX.h>

#include <cstddef>

namespace airscope {

// UTF-8 の文字の区切りを守って、幅 maxWidth に収まるところまで out にコピーする。
// 収まらなければ末尾を ".." にする。
void fitText(M5Canvas& canvas, const char* text, int maxWidth, char* out, size_t outSize);

}  // namespace airscope
