#pragma once
// ch ごとの集計と移動平均（docs/spec.md「計測ロジック 2〜5」）。

#include <cstddef>
#include <cstdint>

#include "ap_info.h"
#include "frame_parser.h"
#include "params.h"

namespace airscope {

// 受信した 1 フレームの情報（ヘッダー以外）
struct RxFrameInfo {
  uint32_t lengthBytes = 0;  // FCS 込み
  uint32_t airtimeUs = 0;    // 推定送信時間（表に無いレートは 0）
  int8_t noiseFloor = 0;     // 0 は値なし
  uint32_t rxTimeUs = 0;     // 受信時刻（µs、一周しても差で比べる）
  bool is11bRate = false;    // 11b のレートで送られたか
};

// 1ch に 1 回滞在したあいだの集計
struct DwellAccum {
  uint32_t frames = 0;
  uint32_t bytes = 0;
  uint64_t airtimeUs = 0;      // 推定送信時間の合計
  uint64_t reservedUs = 0;     // RTS・CTS・ACK・BlockAck の Duration の合計
  uint32_t dataFrames = 0;
  uint32_t dataRetries = 0;
  int32_t noiseSum = 0;
  uint32_t noiseCount = 0;
  uint32_t dwellUs = 0;        // 実際の滞在時間
  uint64_t beaconAirtimeUs = 0;   // ビーコンの推定送信時間の合計
  uint32_t legacy11bFrames = 0;   // 11b のレートで端末から AP へ送られたデータ（ToDS、Null を除く）の数
  // 予約（NAV）の重なりを数えないための作業用。予約が入っている最後の時刻（受信時刻の時計、µs）
  bool hasNav = false;
  uint32_t navEndUs = 0;
};

// 受信した 1 フレームを足す。header が不正（短すぎる）でも、フレーム数・バイト数・送信時間・ノイズは数える。
// 予約は「受信時刻＋送信時間」から Duration の間とし、前の予約と重なった部分は数えない
// （RTS→CTS→データ→BlockAck の Duration は同じ区間を含むため）。予約フレームは受信順に渡すこと。
void addFrame(DwellAccum& acc, const FrameHeader& header, const RxFrameInfo& info);

// 直近 params::kAverageRounds 周の滞在の履歴（1ch 分）
struct ChannelHistory {
  DwellAccum rounds[params::kAverageRounds];
  uint8_t count = 0;  // 入っている数
  uint8_t next = 0;   // 次に書く位置

  void push(const DwellAccum& acc);
  void clear() { *this = ChannelHistory{}; }
};

// 画面に出す ch ごとの指標（履歴の合計から計算）
struct ChannelMetrics {
  uint8_t rounds = 0;            // 平均に使った周回数（0 ならデータなし）
  float packetsPerSec = 0.0f;
  float utilizationPct = 0.0f;   // 観測した送信時間 ÷ 滞在時間（100% で頭打ち）
  float reservedPct = 0.0f;      // Duration から推定した予約時間 ÷ 滞在時間（100% で頭打ち）
  bool hasRetry = false;         // データフレームが params::kMinRetrySamples 以上あったか
  float retryPct = 0.0f;
  bool hasNoise = false;
  float noiseDbm = 0.0f;
  int16_t bssLoadPct = -1;       // その ch の AP の BSS Load 利用率の最大値（無ければ -1）
  float beaconAirtimePct = 0.0f;  // ビーコンの送信時間 ÷ 滞在時間
  uint32_t legacy11bFrames = 0;   // 11b のレートで端末から AP へ送られたデータの数（平均に使った周回の合計）
};

ChannelMetrics computeMetrics(const ChannelHistory& history);

// ノイズが取れている ch の平均ノイズ（dBm）。1ch も無ければ false。
bool meanNoiseDbm(const ChannelMetrics* metrics, size_t count, float& out);

// その ch（primary）の AP の BSS Load 利用率（%）の最大値。BSS Load を出している AP が無ければ -1。
int16_t channelBssLoadPct(const ApTable& table, uint8_t channel);

}  // namespace airscope
