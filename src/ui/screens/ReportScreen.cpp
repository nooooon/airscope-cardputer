#include "ReportScreen.h"

#include <cmath>
#include <cstdarg>
#include <cstring>

#include "ui/text_util.h"
#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kLargeHeight = 15;
constexpr int kSmallHeight = 12;
constexpr int kTextX = 3;
constexpr int kIndentX = 10;

int lround(float v) { return static_cast<int>(std::lround(v)); }

// 文字列 out の後ろに書き足す
void append(char* out, size_t size, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
void append(char* out, size_t size, const char* fmt, ...) {
  const size_t used = std::strlen(out);
  if (used + 1 >= size) return;
  va_list args;
  va_start(args, fmt);
  vsnprintf(out + used, size - used, fmt, args);
  va_end(args);
}

// 推奨 ch の様子（利用率・AP 数・再送）
void describeValues(const ChannelJudgement& j, char* out, size_t size) {
  out[0] = '\0';
  if (j.hasUtil) {
    append(out, size, "利用率 %d%%%s・", lround(j.utilPct), j.utilFromReserved ? "(予約)" : "");
  }
  append(out, size, "AP %u台", static_cast<unsigned>(j.apCount));
  if (j.hasRetry) append(out, size, "・再送 %d%%", lround(j.retryPct));
}

// 理由のビットを短い文に
void describeReasons(const ChannelJudgement& j, char* out, size_t size) {
  out[0] = '\0';
  const char* sep = "";
  if (j.reasons & kReasonStrongAps) {
    append(out, size, "%s重なるAP多(%u台)", sep, static_cast<unsigned>(j.overlapApCount));
    sep = "・";
  }
  if (j.reasons & kReasonHighUtil) {
    append(out, size, "%s利用率%d%%", sep, lround(j.utilPct));
    sep = "・";
  }
  if (j.reasons & kReasonHighRetry) {
    append(out, size, "%s再送%d%%", sep, lround(j.retryPct));
    sep = "・";
  }
  if (j.reasons & kReasonHighNoise) {
    append(out, size, "%sノイズ%+ddB", sep, lround(j.noiseDiffDb));
    sep = "・";
  }
  if (j.reasons & kReasonLegacy11b) {
    append(out, size, "%s11b", sep);
    sep = "・";
  }
  if (j.reasons & kReasonBeaconHeavy) {
    append(out, size, "%sビーコン多", sep);
    sep = "・";
  }
  if (out[0] == '\0') {
    // どれも閾値は超えていないが、合計で高い
    append(out, size, "混雑スコア%u", static_cast<unsigned>(j.scanScore));
    if (j.hasUtil) append(out, size, "・利用率%d%%", lround(j.utilPct));
  }
}
}  // namespace

void ReportScreen::onKey(KeyAction action) {
  if (action == KeyAction::Up && scroll_ > 0) --scroll_;
  if (action == KeyAction::Down) ++scroll_;  // 上限は draw で合わせる
}

ReportScreen::Line* ReportScreen::add(uint16_t color, bool large) {
  if (lineCount_ >= kMaxLines) return nullptr;
  Line* line = &lines_[lineCount_++];
  line->text[0] = '\0';
  line->color = color;
  line->large = large;
  return line;
}

void ReportScreen::build(const Snapshot& data) {
  lineCount_ = 0;
  const Report& r = data.report;
  char buf[kLineBytes];
  Line* l = nullptr;

  // 推奨 ch
  const ChannelJudgement& best = r.channels[r.recommended - params::kMinChannel];
  if ((l = add(theme::colorForScore(best.score), true)) != nullptr) {
    snprintf(l->text, kLineBytes, "推奨 ch%u   判定 %u", static_cast<unsigned>(r.recommended),
             static_cast<unsigned>(best.score));
  }
  describeValues(best, buf, sizeof(buf));
  if ((l = add(theme::kText, false)) != nullptr) snprintf(l->text, kLineBytes, "%s", buf);
  if (preferredOverLowest(r) && (l = add(theme::kTextDim, false)) != nullptr) {
    const ChannelJudgement& low = r.channels[r.lowestChannel - params::kMinChannel];
    snprintf(l->text, kLineBytes, "1・6・11を優先（最小は ch%u 判定%u）",
             static_cast<unsigned>(r.lowestChannel), static_cast<unsigned>(low.score));
  }
  if (best.reasons != 0 && (l = add(theme::kBusy, false)) != nullptr) {
    describeReasons(best, buf, sizeof(buf));
    snprintf(l->text, kLineBytes, "注意：%s", buf);
  }

  // 避ける ch
  if (r.avoidCount == 0) {
    if ((l = add(theme::kText, true)) != nullptr) snprintf(l->text, kLineBytes, "避ける ch：なし");
  } else {
    if ((l = add(theme::kText, true)) != nullptr) snprintf(l->text, kLineBytes, "避ける ch");
    for (uint8_t i = 0; i < r.avoidCount; ++i) {
      const ChannelJudgement& j = r.channels[r.avoid[i] - params::kMinChannel];
      describeReasons(j, buf, sizeof(buf));
      if ((l = add(theme::colorForScore(j.score), false)) != nullptr) {
        snprintf(l->text, kLineBytes, "ch%u（%u）%s", static_cast<unsigned>(r.avoid[i]),
                 static_cast<unsigned>(j.score), buf);
      }
    }
  }

  // 警告
  if (r.warnings != 0) {
    if ((l = add(theme::kWarning, true)) != nullptr) snprintf(l->text, kLineBytes, "警告");
    struct Kind {
      uint16_t bit;
      const char* label;
    };
    const Kind kinds[] = {
        {kReasonLegacy11b, "11b端末・AP"}, {kReasonBeaconHeavy, "ビーコン過多"}, {kReasonHighNoise, "ノイズ高め"}};
    for (const Kind& k : kinds) {
      if ((r.warnings & k.bit) == 0) continue;
      if ((l = add(theme::kWarning, false)) == nullptr) break;
      snprintf(l->text, kLineBytes, "%s：", k.label);
      for (size_t i = 0; i < params::kChannelCount; ++i) {
        if (r.channels[i].reasons & k.bit) {
          append(l->text, kLineBytes, " ch%u", static_cast<unsigned>(i + params::kMinChannel));
        }
      }
    }
  }
}

void ReportScreen::draw(M5Canvas& canvas, int top, const Snapshot& data) {
  if (!data.report.valid) {
    canvas.setFont(theme::fontJa());
    canvas.setTextDatum(middle_center);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(data.sniffer ? "計測中…" : "スキャン中…", theme::kScreenWidth / 2,
                      (top + theme::kScreenHeight) / 2);
    return;
  }
  build(data);

  // 下まで見えたらそれ以上スクロールしない
  const int firstY = top + 2;
  const int areaHeight = theme::kScreenHeight - firstY;
  int maxScroll = 0;
  {
    int h = 0;
    for (int i = lineCount_ - 1; i >= 0; --i) {
      h += lines_[i].large ? kLargeHeight : kSmallHeight;
      if (h > areaHeight) {
        maxScroll = i + 1;
        break;
      }
    }
  }
  if (scroll_ > maxScroll) scroll_ = maxScroll;

  char fitted[kLineBytes];
  int y = firstY;
  canvas.setTextDatum(top_left);
  for (int i = scroll_; i < lineCount_; ++i) {
    const Line& line = lines_[i];
    const int h = line.large ? kLargeHeight : kSmallHeight;
    if (y + h > theme::kScreenHeight) break;  // 行の下が切れるなら描かない
    canvas.setFont(line.large ? theme::fontJa() : theme::fontJaSmall());
    canvas.setTextColor(line.color);
    const int x = line.large ? kTextX : kIndentX;
    fitText(canvas, line.text, theme::kScreenWidth - x - 4, fitted, sizeof(fitted));
    canvas.drawString(fitted, x, y);
    y += h;
  }

  // まだ下に行があれば右端に印
  if (scroll_ < maxScroll) {
    canvas.fillTriangle(theme::kScreenWidth - 6, theme::kScreenHeight - 6, theme::kScreenWidth - 2,
                        theme::kScreenHeight - 6, theme::kScreenWidth - 4, theme::kScreenHeight - 2,
                        theme::kTextDim);
  }
}

}  // namespace airscope
