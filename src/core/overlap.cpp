#include "overlap.h"

#include "params.h"

namespace airscope {

namespace {
constexpr float kHalfWidth20MHz = 2.0f;
constexpr float kHalfWidth40MHz = 4.0f;
}  // namespace

ChannelSpan apSpan(uint8_t channel, SecondChannel second) {
  const float ch = static_cast<float>(channel);
  const float shift = params::kSecondaryChannelOffset / 2.0f;
  switch (second) {
    case SecondChannel::Above: return {ch + shift, kHalfWidth40MHz};
    case SecondChannel::Below: return {ch - shift, kHalfWidth40MHz};
    case SecondChannel::None: break;
  }
  return {ch, kHalfWidth20MHz};
}

}  // namespace airscope
