#include "report.h"

#include <cmath>

namespace airscope {

namespace {

bool inRange(int ch) { return ch >= params::kMinChannel && ch <= params::kMaxChannel; }

// 11b にしか対応しない AP がその ch にいるか
bool hasLegacyOnlyAp(const ApTable& table, uint8_t channel) {
  for (uint8_t i = 0; i < table.count; ++i) {
    const ApInfo& ap = table.aps[i];
    if (ap.channel == channel && ap.phyB && !ap.phyG && !ap.phyN && !ap.phyAx) return true;
  }
  return false;
}

uint8_t toScore(float v) {
  if (v <= 0.0f) return 0;
  if (v >= params::kScoreMax) return params::kScoreMax;
  return static_cast<uint8_t>(std::lround(v));
}

void judgeChannel(const ChannelScores& scores, const ChannelMetrics* metrics, const ApTable& table,
                  bool hasMeanNoise, float meanNoise, size_t i, ChannelJudgement& j) {
  const uint8_t ch = static_cast<uint8_t>(i + params::kMinChannel);
  j.scanScore = scores.score[i];
  j.apCount = scores.apCount[i];
  j.overlapApCount = scores.overlapCount[i];

  float weighted = params::kJudgeWeightScan * j.scanScore;
  float weights = params::kJudgeWeightScan;
  if (metrics != nullptr && metrics[i].rounds > 0) {
    const ChannelMetrics& m = metrics[i];
    j.hasUtil = true;
    j.utilFromReserved = m.reservedPct > m.utilizationPct;
    j.utilPct = j.utilFromReserved ? m.reservedPct : m.utilizationPct;
    weighted += params::kJudgeWeightUtil * j.utilPct;
    weights += params::kJudgeWeightUtil;
    if (m.hasRetry) {
      j.hasRetry = true;
      j.retryPct = m.retryPct;
      weighted += params::kJudgeWeightRetry * j.retryPct;
      weights += params::kJudgeWeightRetry;
    }
    if (m.hasNoise && hasMeanNoise) {
      j.hasNoise = true;
      j.noiseDiffDb = m.noiseDbm - meanNoise;
    }
    if (m.legacy11bFrames >= params::kLegacy11bMinFrames) j.reasons |= kReasonLegacy11b;
    if (m.beaconAirtimePct >= params::kBeaconHeavyPct) j.reasons |= kReasonBeaconHeavy;
  }
  j.score = toScore(weighted / weights);

  if (j.scanScore >= params::kReasonScanScore) j.reasons |= kReasonStrongAps;
  if (j.hasUtil && j.utilPct > params::kUtilFreeMaxPct) j.reasons |= kReasonHighUtil;
  if (j.hasRetry && j.retryPct > params::kRetryFreeMaxPct) j.reasons |= kReasonHighRetry;
  if (j.hasNoise && j.noiseDiffDb >= params::kNoiseHighDiffDb) j.reasons |= kReasonHighNoise;
  if (hasLegacyOnlyAp(table, ch)) j.reasons |= kReasonLegacy11b;
}

// 判定スコアが小さい方（同じなら ch の小さい方）
bool better(const Report& r, uint8_t a, uint8_t b) {
  const uint8_t sa = r.channels[a - params::kMinChannel].score;
  const uint8_t sb = r.channels[b - params::kMinChannel].score;
  return sa != sb ? sa < sb : a < b;
}

}  // namespace

void computeReport(const ChannelScores& scores, const ChannelMetrics* metrics, const ApTable& table,
                   Report& out) {
  out = Report{};

  bool anyAp = false;
  for (uint8_t i = 0; i < table.count; ++i) {
    if (inRange(table.aps[i].channel)) anyAp = true;
  }
  bool anyMetrics = false;
  float meanNoise = 0.0f;
  bool hasMeanNoise = false;
  if (metrics != nullptr) {
    for (size_t i = 0; i < params::kChannelCount; ++i) {
      if (metrics[i].rounds > 0) anyMetrics = true;
    }
    hasMeanNoise = meanNoiseDbm(metrics, params::kChannelCount, meanNoise);
  }
  out.valid = anyAp || anyMetrics;

  for (size_t i = 0; i < params::kChannelCount; ++i) {
    judgeChannel(scores, metrics, table, hasMeanNoise, meanNoise, i, out.channels[i]);
    out.warnings |= out.channels[i].reasons & kWarningMask;
  }
  if (!out.valid) return;

  // 推奨：判定スコアが最小の ch。1・6・11 のどれかと僅差ならそちらを優先する
  uint8_t lowest = params::kMinChannel;
  for (uint8_t ch = params::kMinChannel; ch <= params::kMaxChannel; ++ch) {
    if (better(out, ch, lowest)) lowest = ch;
  }
  out.lowestChannel = lowest;
  out.recommended = lowest;
  uint8_t preferred = params::kPreferredChannels[0];
  bool lowestIsPreferred = false;
  for (uint8_t ch : params::kPreferredChannels) {
    if (better(out, ch, preferred)) preferred = ch;
    if (ch == lowest) lowestIsPreferred = true;
  }
  if (!lowestIsPreferred) {
    const int gap = out.channels[preferred - params::kMinChannel].score -
                    out.channels[lowest - params::kMinChannel].score;
    if (gap <= params::kPreferMarginScore) out.recommended = preferred;
  }

  // 避ける ch：判定スコアが kAvoidMinScore 以上で推奨 ch より高い ch を、高い順に（同点なら小さい ch から）
  const uint8_t recommendedScore = out.channels[out.recommended - params::kMinChannel].score;
  for (size_t n = 0; n < params::kMaxAvoidChannels; ++n) {
    uint8_t worst = 0;
    for (uint8_t ch = params::kMinChannel; ch <= params::kMaxChannel; ++ch) {
      const ChannelJudgement& j = out.channels[ch - params::kMinChannel];
      if (j.score < params::kAvoidMinScore || j.score <= recommendedScore) continue;
      bool taken = false;
      for (uint8_t k = 0; k < out.avoidCount; ++k) {
        if (out.avoid[k] == ch) taken = true;
      }
      if (taken) continue;
      // ch は小さい方から見るので、同点なら先に見た（小さい）ch が残る
      if (worst == 0 || out.channels[ch - params::kMinChannel].score >
                            out.channels[worst - params::kMinChannel].score) {
        worst = ch;
      }
    }
    if (worst == 0) break;
    out.avoid[out.avoidCount++] = worst;
  }
}

}  // namespace airscope
