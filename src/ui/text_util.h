#pragma once
// 描画用の文字列ユーティリティ。

#include <M5GFX.h>

#include <cstddef>

#include "data/DataStore.h"

namespace airscope {

// UTF-8 の文字の区切りを守って、幅 maxWidth に収まるところまで out にコピーする。
// 収まらなければ末尾を ".." にする。
void fitText(M5Canvas& canvas, const char* text, int maxWidth, char* out, size_t outSize);

// 巡回受信の値を出す画面（トラフィック・解析）で、まだ値を出せないときの案内を描く。
// スキャン方式のとき、または巡回をまだ始めていないときに描いて true を返す。
bool drawSnifferNotice(M5Canvas& canvas, int top, const Snapshot& data);

}  // namespace airscope
