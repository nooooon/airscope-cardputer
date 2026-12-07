#pragma once
// 計算式の初期値（重み・閾値・時間）を 1 か所にまとめる。
// 値は docs/spec.md の「計測ロジック」に従う。実測しながら調整する。

#include <cstddef>
#include <cstdint>

namespace airscope {
namespace params {

// 対象チャンネル（日本の 2.4GHz：ch1〜13）
constexpr uint8_t kMinChannel = 1;
constexpr uint8_t kMaxChannel = 13;
constexpr size_t kChannelCount = kMaxChannel - kMinChannel + 1;

// 混雑スコア：ch の差 d ごとの重なりの重み w(d)。d が 4 以上は 0。
constexpr float kOverlapWeights[] = {1.0f, 0.75f, 0.5f, 0.25f};
constexpr int kOverlapWeightCount = sizeof(kOverlapWeights) / sizeof(kOverlapWeights[0]);

// AP 1 台の強さ：kStrengthZeroDbm で 0、kStrengthFullDbm 以上で 1、その間は dB の直線
constexpr float kStrengthZeroDbm = -90.0f;
constexpr float kStrengthFullDbm = -50.0f;
// 強い AP がこの台数分（強さの合計）で混雑スコア 100（頭打ち）
constexpr float kScoreFullAps = 3.0f;

// 40MHz 幅の AP のセカンダリ ch は primary から ±4ch
constexpr int kSecondaryChannelOffset = 4;

// 混雑スコア・判定スコアの最大値
constexpr uint8_t kScoreMax = 100;

// AP テーブル
constexpr size_t kMaxAps = 64;
// この回数のスキャンで続けて見えなかった AP を表から消す
constexpr uint32_t kApExpireScans = 3;

// スキャン（パッシブ）
constexpr uint32_t kScanPassiveMsPerChannel = 300;
// 1 回のスキャンが終わってから次を始めるまでの間隔
constexpr uint32_t kScanIntervalMs = 500;

// --- 巡回受信（P2） ---
// 1ch あたりの滞在時間（ms）。既定値と、トラフィック画面で切り替えられる値
constexpr uint32_t kDwellDefaultMs = 250;
constexpr uint32_t kDwellOptionsMs[] = {100, 250, 500, 1000};
constexpr size_t kDwellOptionCount = sizeof(kDwellOptionsMs) / sizeof(kDwellOptionsMs[0]);

// 表示する指標は直近この周回数の移動平均
constexpr size_t kAverageRounds = 5;

// 再送率を出すのに必要な最少データフレーム数（足りなければ「--」）
constexpr uint32_t kMinRetrySamples = 20;

// 送信時間の推定に使うプリアンブル（µs）
constexpr uint32_t kPreamble11bLongUs = 192;
constexpr uint32_t kPreamble11bShortUs = 96;
constexpr uint32_t kPreambleOfdmUs = 20;  // 11g
constexpr uint32_t kPreambleHtUs = 36;    // 11n（HT-mixed：L-STF/LTF/SIG + HT-SIG + HT-STF + HT-LTF 1 本）

// 受信コールバックでリングバッファにコピーするフレーム先頭の長さ（バイト）
constexpr size_t kBeaconCopyBytes = 384;  // IE を読むため長め
constexpr size_t kFrameCopyBytes = 40;    // ヘッダーだけ

}  // namespace params
}  // namespace airscope
