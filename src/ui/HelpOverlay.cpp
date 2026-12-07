#include "HelpOverlay.h"

#include <cstdio>

#include "ui/help_text.h"
#include "ui/text_util.h"
#include "ui/theme.h"

namespace airscope {

namespace {
constexpr int kTextX = 3;
constexpr size_t kLineBytes = 96;

// 見出しの下に並べる行：画面の操作、「共通」の見出し、共通の操作
struct Row {
  bool heading;
  const help::Line* line;
};

Row rowAt(const help::Page& page, size_t i) {
  if (i < page.count) return Row{false, &page.lines[i]};
  if (i == page.count) return Row{true, nullptr};
  return Row{false, &help::kCommon[i - page.count - 1]};
}
}  // namespace

void HelpOverlay::onKey(KeyAction action) {
  if (action == KeyAction::Up && scroll_ > 0) --scroll_;
  if (action == KeyAction::Down) ++scroll_;  // 上限は draw で合わせる
}

void HelpOverlay::draw(M5Canvas& canvas, int top, const char* screenName) {
  if (!open_) return;
  canvas.fillRect(0, top, theme::kScreenWidth, theme::kScreenHeight - top, theme::kBackground);

  char text[kLineBytes];
  char fitted[kLineBytes];

  const help::Page& page = help::kScreenPages[screen_ < kScreenCount ? screen_ : 0];
  const int rows = static_cast<int>(page.count + 1 + help::kCommonCount);
  const int firstY = top + 2 + theme::kHelpTitleHeight;
  const int visible = (theme::kScreenHeight - firstY) / theme::kHelpRowHeight;
  const int maxScroll = rows > visible ? rows - visible : 0;
  if (scroll_ > maxScroll) scroll_ = maxScroll;

  // 見出し（スクロールしない）。続きがあるときは、右にスクロールのキーを出す
  int hintWidth = 0;
  canvas.setFont(theme::fontJaSmall());
  if (maxScroll > 0) {
    static constexpr char kScrollHint[] = "; . で続き";
    hintWidth = canvas.textWidth(kScrollHint) + 6;
    canvas.setTextDatum(top_right);
    canvas.setTextColor(theme::kTextDim);
    canvas.drawString(kScrollHint, theme::kScreenWidth - kTextX, top + 4);
  }
  canvas.setTextDatum(top_left);
  canvas.setFont(theme::fontJa());
  canvas.setTextColor(theme::kHighlight);
  snprintf(text, sizeof(text), "ヘルプ：%s", screenName);
  fitText(canvas, text, theme::kScreenWidth - kTextX * 2 - hintWidth, fitted, sizeof(fitted));
  canvas.drawString(fitted, kTextX, top + 2);

  canvas.setFont(theme::fontJaSmall());
  for (int r = 0; r < visible && scroll_ + r < rows; ++r) {
    const Row row = rowAt(page, static_cast<size_t>(scroll_ + r));
    const int y = firstY + r * theme::kHelpRowHeight;
    if (row.heading) {
      canvas.setTextColor(theme::kTextDim);
      canvas.drawString("共通", kTextX, y);
      const int lineX = kTextX + canvas.textWidth("共通") + 4;
      canvas.drawFastHLine(lineX, y + theme::kHelpRowHeight / 2, theme::kScreenWidth - lineX - kTextX,
                           theme::kTextDim);
      continue;
    }
    int textX = kTextX;
    if (row.line->key[0] != '\0') {
      canvas.setTextColor(theme::kHighlight);
      canvas.drawString(row.line->key, kTextX, y);
      textX = kTextX + theme::kHelpKeyWidth;
    }
    canvas.setTextColor(theme::kText);
    fitText(canvas, row.line->text, theme::kScreenWidth - textX - 8, fitted, sizeof(fitted));
    canvas.drawString(fitted, textX, y);
  }

  // まだ下に行があれば右下に印（レポート画面と同じ）
  if (scroll_ < maxScroll) {
    canvas.fillTriangle(theme::kScreenWidth - 6, theme::kScreenHeight - 6, theme::kScreenWidth - 2,
                        theme::kScreenHeight - 6, theme::kScreenWidth - 4, theme::kScreenHeight - 2,
                        theme::kTextDim);
  }
}

}  // namespace airscope
