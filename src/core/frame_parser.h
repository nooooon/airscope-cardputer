#pragma once
// 802.11 フレームのヘッダー解析（種別、Retry フラグ、Duration、アドレス）。
// ペイロードは読まない。

#include <cstddef>
#include <cstdint>

namespace airscope {

enum class FrameType : uint8_t { Management = 0, Control = 1, Data = 2, Extension = 3 };

namespace subtype {
// 管理フレーム
constexpr uint8_t kProbeResponse = 5;
constexpr uint8_t kBeacon = 8;
// 制御フレーム
constexpr uint8_t kBlockAckRequest = 8;
constexpr uint8_t kBlockAck = 9;
constexpr uint8_t kPsPoll = 10;
constexpr uint8_t kRts = 11;
constexpr uint8_t kCts = 12;
constexpr uint8_t kAck = 13;
}  // namespace subtype

struct FrameHeader {
  bool valid = false;  // ヘッダーを読める長さがあったか
  FrameType type = FrameType::Management;
  uint8_t subtype = 0;
  bool toDs = false;
  bool fromDs = false;
  bool retry = false;
  bool durationValid = false;  // Duration 欄が時間（µs）を表すか（PS-Poll の AID などは false）
  uint16_t durationUs = 0;
  const uint8_t* addr1 = nullptr;  // 受信先
  const uint8_t* addr2 = nullptr;  // 送信元（ACK・CTS には無い）
  const uint8_t* addr3 = nullptr;  // 管理フレームでは BSSID
  size_t headerLength = 0;         // ヘッダーのバイト数（本体はこの後ろ）
};

// data はフレームの先頭（Frame Control から）、len は読めるバイト数。
FrameHeader parseFrameHeader(const uint8_t* data, size_t len);

// QoS なしのふつうのデータフレーム（サブタイプ Data = 0）か。11n の端末は WMM が必須なので QoS Data を使う
inline bool isPlainData(const FrameHeader& header) {
  return header.valid && header.type == FrameType::Data && header.subtype == 0;
}

// Duration を「予約時間」として数える制御フレーム（RTS・CTS・ACK・BlockAck）か
bool isReservationFrame(const FrameHeader& header);

// 受信したフレームの末尾には FCS（4 バイト）が付いている。
constexpr size_t kFcsLength = 4;

// 解析に渡す長さ。frameLength は FCS 込みの長さ、copied は実際にコピーしたバイト数。
// 全部コピーできていれば FCS を除き、途中で切っていれば（FCS は入っていないので）copied のまま。
inline size_t frameLengthWithoutFcs(size_t frameLength, size_t copied) {
  if (copied < frameLength) return copied;
  return frameLength > kFcsLength ? frameLength - kFcsLength : 0;
}

// ビーコンか（受信コールバックで振り分けに使う。Frame Control の 1 バイト目だけを見る）
inline bool isBeaconFrameControl(uint8_t fc0) { return fc0 == 0x80; }

}  // namespace airscope
