#pragma once
// 総合判定と警告（docs/spec.md「計測ロジック 6・7」）。文言は作らず、値と理由のビットを返す。
// ハード非依存。

#include <cstddef>
#include <cstdint>

#include "ap_info.h"
#include "params.h"
#include "scoring.h"
#include "stats.h"

namespace airscope {

// ch ごとの理由のビット
enum ReasonBit : uint16_t {
  kReasonStrongAps = 1u << 0,    // 強い AP が多い（混雑スコアが高い）
  kReasonHighUtil = 1u << 1,     // 利用率が高い
  kReasonHighRetry = 1u << 2,    // 再送が多い
  kReasonHighNoise = 1u << 3,    // ノイズが高い（警告）
  kReasonLegacy11b = 1u << 4,    // 11b の端末か AP がいる（警告）
  kReasonBeaconHeavy = 1u << 5,  // ビーコン過多（警告）
};
// 理由のうち、警告として出すもの
constexpr uint16_t kWarningMask = kReasonHighNoise | kReasonLegacy11b | kReasonBeaconHeavy;

struct ChannelJudgement {
  uint8_t score = 0;      // 判定スコア 0〜100
  uint8_t scanScore = 0;  // 混雑スコア 0〜100
  uint8_t apCount = 0;    // その ch（primary）の AP 数
  uint8_t overlapApCount = 0;  // その ch に重なる AP の数（「強い AP が多い」の台数）
  bool hasUtil = false;
  float utilPct = 0.0f;   // 判定に使った利用率（観測と予約の大きい方）
  bool utilFromReserved = false;  // 予約（Duration 推定）の方が大きかった
  bool hasRetry = false;
  float retryPct = 0.0f;
  bool hasNoise = false;
  float noiseDiffDb = 0.0f;  // 全 ch の平均との差
  uint16_t reasons = 0;      // ReasonBit の組み合わせ
};

struct Report {
  bool valid = false;       // AP か計測値が 1 つでもあれば true
  ChannelJudgement channels[params::kChannelCount];  // index 0 が ch1
  uint8_t recommended = 0;  // 推奨 ch（valid でなければ 0）
  uint8_t lowestChannel = 0;  // 判定スコアが最小の ch（1・6・11 を優先したときは recommended と違う）
  uint8_t avoid[params::kMaxAvoidChannels] = {};  // 避ける ch（判定スコアの高い順）
  uint8_t avoidCount = 0;
  uint16_t warnings = 0;    // 全 ch の警告ビットの OR
};

// metrics は ch1〜13 の指標（スキャン方式なら nullptr）。
void computeReport(const ChannelScores& scores, const ChannelMetrics* metrics, const ApTable& table,
                   Report& out);

// 推奨 ch が 1・6・11 を優先した結果か
inline bool preferredOverLowest(const Report& r) {
  return r.valid && r.recommended != r.lowestChannel;
}

}  // namespace airscope
