#include "airtime.h"

#include "params.h"

namespace airscope {

namespace {

// ESP-IDF の WIFI_PHY_RATE_* の番号 → kbps（11b/g）。0 は無効。
// 0x00〜0x03：11b 長プリアンブル、0x05〜0x07：11b 短プリアンブル、0x08〜0x0F：11g
constexpr uint32_t kLegacyRateKbps[16] = {
    1000, 2000, 5500, 11000,  // 0x00〜0x03
    0,                        // 0x04（無い）
    2000, 5500, 11000,        // 0x05〜0x07
    48000, 24000, 12000, 6000, 54000, 36000, 18000, 9000,  // 0x08〜0x0F
};

// 11n（1 ストリーム、MCS0〜7）、Long GI の kbps
constexpr uint32_t kHt20Kbps[8] = {6500, 13000, 19500, 26000, 39000, 52000, 58500, 65000};
constexpr uint32_t kHt40Kbps[8] = {13500, 27000, 40500, 54000, 81000, 108000, 121500, 135000};

constexpr uint8_t kSigModeLegacy = 0;
constexpr uint8_t kSigModeHt = 1;

bool is11b(uint8_t rate) { return rate <= 0x07; }
bool is11bShort(uint8_t rate) { return rate >= 0x05 && rate <= 0x07; }

}  // namespace

bool is11bRate(const RxRate& r) {
  return r.sigMode == kSigModeLegacy && is11b(r.rate) && kLegacyRateKbps[r.rate] != 0;
}

uint32_t phyRateKbps(const RxRate& r) {
  if (r.sigMode == kSigModeLegacy) {
    return r.rate < 16 ? kLegacyRateKbps[r.rate] : 0;
  }
  if (r.sigMode == kSigModeHt) {
    if (r.mcs >= 8) return 0;  // S3 は 1 ストリームまで
    const uint32_t base = r.cwb40 ? kHt40Kbps[r.mcs] : kHt20Kbps[r.mcs];
    return r.sgi ? base * 10 / 9 : base;
  }
  return 0;
}

uint32_t preambleUs(const RxRate& r) {
  if (phyRateKbps(r) == 0) return 0;
  if (r.sigMode == kSigModeLegacy && is11b(r.rate)) {
    return is11bShort(r.rate) ? params::kPreamble11bShortUs : params::kPreamble11bLongUs;
  }
  return r.sigMode == kSigModeHt ? params::kPreambleHtUs : params::kPreambleOfdmUs;
}

uint32_t airtimeUs(const RxRate& r, uint32_t lengthBytes) {
  const uint32_t kbps = phyRateKbps(r);
  if (kbps == 0) return 0;
  // 8 × len[bit] / (kbps × 1000)[bit/s] × 1e6[µs] = 8000 × len / kbps（切り上げ）
  const uint64_t bitsTimes1000 = static_cast<uint64_t>(lengthBytes) * 8000u;
  const uint32_t payloadUs = static_cast<uint32_t>((bitsTimes1000 + kbps - 1) / kbps);
  return preambleUs(r) + payloadUs;
}

}  // namespace airscope
