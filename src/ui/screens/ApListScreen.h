#pragma once
// 画面 3：AP 一覧。;/. で選択、,// で RSSI 順と ch 順を切り替える。
// Enter で選択中の AP の詳細、` で一覧に戻る（詳細では ;/. で前後の AP）。

#include "core/ap_table.h"
#include "ui/Screen.h"

namespace airscope {

class ApListScreen : public Screen {
 public:
  const char* name() const override { return "AP一覧"; }
  void onEnter() override { detail_ = false; }  // 画面に戻ったら一覧から
  void onKey(KeyAction action) override;
  void draw(M5Canvas& canvas, int top, const Snapshot& data) override;

 private:
  void updateSelection(const Snapshot& data, size_t n);
  int findSelected(const Snapshot& data, size_t n) const;
  void drawList(M5Canvas& canvas, int top, const Snapshot& data, size_t n);
  void drawDetail(M5Canvas& canvas, int top, const Snapshot& data, size_t n);

  SortMode sortMode_ = SortMode::Rssi;
  uint8_t order_[params::kMaxAps];
  int selected_ = 0;       // 並べ替えた後の位置
  int scrollTop_ = 0;      // 画面の一番上に出す位置
  bool movedByKey_ = false;
  bool detail_ = false;    // 詳細を表示中
  bool hasSelectedBssid_ = false;
  uint8_t selectedBssid_[6] = {};  // 並び順が変わっても同じ AP を選び続けるため（RAM 上のみ）
};

}  // namespace airscope
