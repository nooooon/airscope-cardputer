#pragma once
// 操作ヘルプ（h キー）の文言。画面ごとの操作と、共通の操作・ステータスバーの見方。
// 画面の onKey を変えたら、ここも合わせる。

#include <cstddef>

#include "ui/ScreenIds.h"

namespace airscope {
namespace help {

// key が空なら、説明だけの行（左端から書く）
struct Line {
  const char* key;
  const char* text;
};

struct Page {
  const Line* lines;
  size_t count;
};

inline constexpr Line kOverview[] = {
    {"", "ch ごとの混雑スコア。緑は空き、赤は混雑"},
    {"", "枠で囲んだ ch がおすすめ"},
    {"", "この画面だけのキー操作はなし"},
};
inline constexpr Line kOverlap[] = {
    {"", "AP を山の形で描く。縦は強さ、横は ch"},
    {"", "山が重なる ch ほど混線しやすい"},
    {"", "この画面だけのキー操作はなし"},
};
inline constexpr Line kApList[] = {
    {";  .", "AP を選ぶ"},
    {",  /", "並べ替え（強さ順／ch 順）"},
    {"Enter", "選んだ AP の詳細"},
    {"`", "詳細から一覧に戻る"},
    {"f", "選んだ AP を音で探す"},
};
inline constexpr Line kTraffic[] = {
    {";  .", "利用率／パケット数の切り替え"},
    {",  /", "1ch の滞在時間（100〜1000ms）"},
    {"", "▼ がいま受信している ch（巡回受信のみ）"},
};
inline constexpr Line kAnalysis[] = {
    {"", "ch ごとの利用率・再送率・ノイズ"},
    {"", "ノイズは目安。ch 同士の差で見る"},
    {"", "この画面だけのキー操作はなし"},
};
inline constexpr Line kReport[] = {
    {";  .", "スクロール"},
    {"", "推奨 ch・避ける ch とその理由、警告"},
};
inline constexpr Line kWaterfall[] = {
    {";  .", "利用率／判定スコアの切り替え"},
    {"", "上が新しい。1 行が 1 周か 1 スキャン"},
};
inline constexpr Line kFinder[] = {
    {",  /", "音量（0 は消音）"},
    {"`", "AP 一覧に戻る（巡回を再開）"},
    {"", "近づくほど音が高く、速くなる"},
};
inline constexpr Line kBle[] = {
    {";  .", "種類の一覧をスクロール"},
    {"Space", "スキャンの一時停止／やり直し"},
    {"`", "前の画面に戻る（Wi-Fi を再開）"},
    {"", "BLE 画面の間は Wi-Fi の計測を止める"},
};

template <size_t N>
constexpr Page page(const Line (&lines)[N]) {
  return Page{lines, N};
}

// 画面の並び（ScreenIds.h）と同じ順
inline constexpr Page kScreenPages[] = {
    page(kOverview), page(kOverlap), page(kApList), page(kTraffic), page(kAnalysis),
    page(kReport),   page(kWaterfall), page(kFinder), page(kBle),
};
static_assert(sizeof(kScreenPages) / sizeof(kScreenPages[0]) == kScreenCount,
              "ヘルプの文言は画面の数だけ用意する");

// どの画面でも共通の操作とステータスバーの見方
inline constexpr Line kCommon[] = {
    {"1〜7", "画面の切り替え"},
    {"b", "BLE 画面"},
    {"Space", "計測の一時停止／再開"},
    {"h  `", "ヘルプを閉じる"},
    {"RX", "巡回受信中（FIND は AP 探索中）"},
    {"SCAN", "スキャン方式で計測中"},
    {"BLE", "BLE 画面で受信中"},
    {"PAUSE", "一時停止中"},
    {"WAIT", "BLE のために Wi-Fi を止めている途中"},
    {"ERR", "始められず、やり直し中"},
    {"!", "警告あり（6 レポートで見る）"},
};
inline constexpr size_t kCommonCount = sizeof(kCommon) / sizeof(kCommon[0]);

}  // namespace help
}  // namespace airscope
