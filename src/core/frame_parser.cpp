#include "frame_parser.h"

namespace airscope {

namespace {
constexpr size_t kAddrLen = 6;
constexpr size_t kMinControlHeader = 10;  // FC + Duration + addr1
constexpr size_t kControlWithAddr2 = 16;  // + addr2
constexpr size_t kMgmtHeader = 24;        // FC + Duration + addr1〜3 + Sequence
constexpr size_t kDataAddr4 = 6;
constexpr size_t kQosControl = 2;
constexpr size_t kHtControl = 4;
constexpr uint8_t kFlagToDs = 0x01;
constexpr uint8_t kFlagFromDs = 0x02;
constexpr uint8_t kFlagRetry = 0x08;
constexpr uint8_t kFlagOrder = 0x80;  // 管理・QoS データでは HT Control（+HTC）が付く
constexpr uint16_t kDurationIdBit = 0x8000;

bool controlHasAddr2(uint8_t sub) {
  switch (sub) {
    case subtype::kRts:
    case subtype::kBlockAckRequest:
    case subtype::kBlockAck:
    case subtype::kPsPoll:
    case 14:  // CF-End
    case 15:  // CF-End + CF-Ack
      return true;
    default:
      return false;
  }
}
}  // namespace

FrameHeader parseFrameHeader(const uint8_t* data, size_t len) {
  FrameHeader h;
  if (data == nullptr || len < kMinControlHeader) return h;

  const uint8_t fc0 = data[0];
  const uint8_t fc1 = data[1];
  h.type = static_cast<FrameType>((fc0 >> 2) & 0x03);
  h.subtype = static_cast<uint8_t>((fc0 >> 4) & 0x0F);
  h.toDs = (fc1 & kFlagToDs) != 0;
  h.fromDs = (fc1 & kFlagFromDs) != 0;
  h.retry = (fc1 & kFlagRetry) != 0;

  const uint16_t duration = static_cast<uint16_t>(data[2] | (data[3] << 8));
  h.durationValid = (duration & kDurationIdBit) == 0;
  h.durationUs = h.durationValid ? duration : 0;
  h.addr1 = data + 4;

  switch (h.type) {
    case FrameType::Control:
      if (controlHasAddr2(h.subtype)) {
        if (len < kControlWithAddr2) return h;
        h.addr2 = data + 4 + kAddrLen;
        h.headerLength = kControlWithAddr2;
      } else {
        h.headerLength = kMinControlHeader;
      }
      break;
    case FrameType::Management:
    case FrameType::Data: {
      size_t need = kMgmtHeader;
      bool canHaveHtc = h.type == FrameType::Management;
      if (h.type == FrameType::Data) {
        if (h.toDs && h.fromDs) need += kDataAddr4;
        if (h.subtype & 0x08) {  // QoS データ
          need += kQosControl;
          canHaveHtc = true;
        }
      }
      if (canHaveHtc && (fc1 & kFlagOrder) != 0) need += kHtControl;
      if (len < need) return h;
      h.addr2 = data + 4 + kAddrLen;
      h.addr3 = data + 4 + kAddrLen * 2;
      h.headerLength = need;
      break;
    }
    case FrameType::Extension:
      return h;  // 使わない
  }
  h.valid = true;
  return h;
}

bool isReservationFrame(const FrameHeader& header) {
  if (!header.valid || header.type != FrameType::Control || !header.durationValid) return false;
  switch (header.subtype) {
    case subtype::kRts:
    case subtype::kCts:
    case subtype::kAck:
    case subtype::kBlockAck:
      return true;
    default:
      return false;
  }
}

}  // namespace airscope
