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

// --- 色分けと理由の閾値（UI の色と総合判定の理由で同じ値を使う） ---
// 混雑スコア・判定スコア：〜33 は空き、〜66 はやや混雑、それ以上は混雑
constexpr uint8_t kScoreFreeMax = 33;
constexpr uint8_t kScoreBusyMax = 66;
// 利用率（%）：〜30 は空き、〜60 はやや混雑
constexpr float kUtilFreeMaxPct = 30.0f;
constexpr float kUtilBusyMaxPct = 60.0f;
// 再送率（%）：〜10 は空き、〜25 はやや混雑
constexpr float kRetryFreeMaxPct = 10.0f;
constexpr float kRetryBusyMaxPct = 25.0f;
// ノイズが全 ch の平均よりこれ以上高ければ「ノイズ高め」（dB）
constexpr float kNoiseHighDiffDb = 5.0f;

// --- 総合判定（P3、docs/spec.md「計測ロジック 6」） ---
constexpr float kJudgeWeightScan = 0.4f;
constexpr float kJudgeWeightUtil = 0.4f;
constexpr float kJudgeWeightRetry = 0.2f;
// 判定スコアの差がこれ以内なら 1・6・11 を優先する
constexpr uint8_t kPreferredChannels[] = {1, 6, 11};
constexpr size_t kPreferredChannelCount = sizeof(kPreferredChannels) / sizeof(kPreferredChannels[0]);
constexpr uint8_t kPreferMarginScore = 10;
// 判定スコアがこれ以上の ch を「避ける ch」として高い順に最大 kMaxAvoidChannels 個出す
constexpr uint8_t kAvoidMinScore = 50;
constexpr size_t kMaxAvoidChannels = 3;
// 混雑スコアがこれ以上なら理由に「強い AP が多い」
constexpr uint8_t kReasonScanScore = 50;

// --- 警告（P3、docs/spec.md「計測ロジック 7」） ---
// 11b のレートで端末から AP へ送られたデータが、直近の周回でこれ以上あれば「11b 端末あり」
constexpr uint32_t kLegacy11bMinFrames = 3;
// ビーコンの送信時間が滞在時間のこの割合（%）以上なら「ビーコン過多」
constexpr float kBeaconHeavyPct = 10.0f;

// --- AP 詳細（P3、docs/spec.md「計測ロジック 8」） ---
// 端末の表（MAC は RAM 上の重複判定だけに使う）
constexpr size_t kMaxStations = 128;
// この周回数続けて見えなかった端末を表から消す
constexpr uint32_t kStationExpireRounds = 3;
// AP ごとの通信量の指数移動平均の係数（kAverageRounds 周相当：2 / (5 + 1)）
constexpr float kApTrafficAlpha = 2.0f / (static_cast<float>(kAverageRounds) + 1.0f);

// --- ウォーターフォール（P3） ---
constexpr size_t kWaterfallRows = 100;  // 1 行 = 1 周

// --- AP 探索（P4、docs/spec.md「計測ロジック 10」） ---
constexpr float kFinderRssiAlpha = 0.3f;    // RSSI の指数移動平均の係数
constexpr uint32_t kFinderLostMs = 3000;    // この間ビーコンが無ければ「見失った」
constexpr float kFinderWeakDbm = -90.0f;    // 低い音・遅い間隔になる RSSI
constexpr float kFinderStrongDbm = -30.0f;  // 高い音・速い間隔になる RSSI
constexpr uint32_t kFinderToneLowHz = 400;
constexpr uint32_t kFinderToneHighHz = 2000;
constexpr uint32_t kFinderIntervalSlowMs = 1000;
constexpr uint32_t kFinderIntervalFastMs = 100;
constexpr uint32_t kFinderToneMs = 50;      // 1 回の音の長さ
constexpr uint8_t kFinderVolumeSteps = 5;   // 音量 0（消音）〜5
constexpr uint8_t kFinderDefaultVolume = 3;

// --- BLE（P4、docs/spec.md「計測ロジック 11」） ---
constexpr size_t kBleMaxDevices = 128;
constexpr uint32_t kBleExpireMs = 30000;   // この間見えなかった機器を表から消す
constexpr size_t kBleAdvMaxBytes = 31;     // 広告データの最大長（レガシー広告）
constexpr uint32_t kBleRateWindowMs = 1000;  // 広告の頻度を数える区間
constexpr float kBleRateAlpha = 0.3f;      // 広告/s の指数移動平均の係数
// RSSI の分布の区切り（dBm）：-50 以上、-60 以上、…、-90 未満の 6 区分
constexpr int8_t kBleRssiEdges[] = {-50, -60, -70, -80, -90};
constexpr size_t kBleRssiBucketCount = sizeof(kBleRssiEdges) / sizeof(kBleRssiEdges[0]) + 1;

}  // namespace params
}  // namespace airscope
