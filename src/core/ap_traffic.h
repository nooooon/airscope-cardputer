#pragma once
// AP ごとの通信量と端末数（docs/spec.md「計測ロジック 8」）。ハード非依存。

#include <cstdint>

#include "ap_info.h"
#include "frame_parser.h"
#include "stations.h"

namespace airscope {

// データフレームを 1 つ数える。ToDS/FromDS から AP（BSSID）と端末を決め、表にある AP なら
// 端末を記録する。今滞在している ch が AP の ch と同じときだけ、AP の滞在中の数を足す。
// AP どうし（WDS）や IBSS のフレーム、表に無い AP のフレームは数えない。
void accountDataFrame(ApTable& table, StationTable& stations, const FrameHeader& header,
                      uint32_t lengthBytes, uint8_t currentChannel, uint32_t round);

// ch の滞在が終わったときに呼ぶ。その ch の AP の滞在中の数を指数移動平均に入れて、0 に戻す。
void finishApDwell(ApTable& table, uint8_t channel, uint32_t dwellUs);

// 滞在中の数を平均に入れずに捨てる（滞在を始めるとき。一時停止で中断した滞在の分を残さない）
void discardApDwell(ApTable& table);

// 各 AP の端末数を端末の表から入れ直す
void updateStationCounts(ApTable& table, const StationTable& stations);

// AP の再送率（%）。サンプルが足りなければ false
bool apRetryPct(const ApTraffic& traffic, float& out);

}  // namespace airscope
