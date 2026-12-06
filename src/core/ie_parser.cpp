#include "ie_parser.h"

#include <cstring>

#include "frame_parser.h"

namespace airscope {

namespace {

constexpr size_t kFixedFields = 12;  // Timestamp(8) + Beacon Interval(2) + Capability(2)
constexpr uint16_t kCapabilityPrivacy = 0x0010;
constexpr size_t kSsidMax = 32;

// IEEE 802.11 の OUI と、WPA（v1）のベンダー IE
constexpr uint8_t kOuiIeee[3] = {0x00, 0x0F, 0xAC};
constexpr uint8_t kOuiMicrosoft[3] = {0x00, 0x50, 0xF2};
constexpr uint8_t kMsTypeWpa = 1;
constexpr uint8_t kMsTypeWmm = 2;

// RSN の AKM（認証方式）
constexpr uint8_t kAkm8021x = 1;
constexpr uint8_t kAkmPsk = 2;
constexpr uint8_t kAkmFt8021x = 3;
constexpr uint8_t kAkmFtPsk = 4;
constexpr uint8_t kAkm8021xSha256 = 5;
constexpr uint8_t kAkmPskSha256 = 6;
constexpr uint8_t kAkmSae = 8;
constexpr uint8_t kAkmFtSae = 9;
constexpr uint8_t kAkmSuiteB = 11;
constexpr uint8_t kAkmSuiteB192 = 12;
constexpr uint8_t kAkmOwe = 18;

// HT Operation の 2 バイト目
constexpr uint8_t kHtOpSecondaryMask = 0x03;
constexpr uint8_t kHtOpSecondaryAbove = 1;
constexpr uint8_t kHtOpSecondaryBelow = 3;
constexpr uint8_t kHtOpAnyWidth = 0x04;

struct RsnInfo {
  bool present = false;
  bool psk = false;
  bool sae = false;
  bool eap = false;
  bool owe = false;
};

bool isBeaconOrProbeResponse(const FrameHeader& h) {
  return h.valid && h.type == FrameType::Management &&
         (h.subtype == subtype::kBeacon || h.subtype == subtype::kProbeResponse);
}

uint16_t le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

void parseRates(const uint8_t* p, uint8_t len, ApInfo& out) {
  for (uint8_t i = 0; i < len; ++i) {
    switch (p[i] & 0x7F) {  // 500kbps 単位。最上位ビットは「必須レート」の印
      case 2: case 4: case 11: case 22:  // 1, 2, 5.5, 11Mbps
        out.phyB = true;
        break;
      case 12: case 18: case 24: case 36: case 48: case 72: case 96: case 108:  // 6〜54Mbps
        out.phyG = true;
        break;
      default:  // HT などの BSS Membership Selector
        break;
    }
  }
}

void parseRsn(const uint8_t* p, uint8_t len, RsnInfo& rsn) {
  rsn.present = true;
  // Version(2) + Group Cipher(4)
  size_t pos = 6;
  if (len < pos + 2) return;
  const uint16_t pairwise = le16(p + pos);
  pos += 2 + static_cast<size_t>(pairwise) * 4;
  if (len < pos + 2) return;
  const uint16_t akmCount = le16(p + pos);
  pos += 2;
  for (uint16_t i = 0; i < akmCount && pos + 4 <= len; ++i, pos += 4) {
    if (std::memcmp(p + pos, kOuiIeee, 3) != 0) continue;
    switch (p[pos + 3]) {
      case kAkmPsk: case kAkmFtPsk: case kAkmPskSha256:
        rsn.psk = true;
        break;
      case kAkmSae: case kAkmFtSae:
        rsn.sae = true;
        break;
      case kAkm8021x: case kAkmFt8021x: case kAkm8021xSha256: case kAkmSuiteB: case kAkmSuiteB192:
        rsn.eap = true;
        break;
      case kAkmOwe:
        rsn.owe = true;
        break;
      default:
        break;
    }
  }
}

bool isMicrosoftVendor(const uint8_t* p, uint8_t len, uint8_t type) {
  return len >= 4 && std::memcmp(p, kOuiMicrosoft, 3) == 0 && p[3] == type;
}

Security decideSecurity(const RsnInfo& rsn, bool wpa1, bool privacy) {
  if (rsn.present) {
    if (rsn.eap) return Security::Enterprise;
    if (rsn.psk && rsn.sae) return Security::Wpa2Wpa3;
    if (rsn.sae) return Security::Wpa3;
    if (rsn.psk) return wpa1 ? Security::WpaWpa2 : Security::Wpa2;
    if (rsn.owe) return Security::Owe;
    return Security::Unknown;
  }
  if (wpa1) return Security::Wpa;
  return privacy ? Security::Wep : Security::Open;
}

// 匿名化しても残す（中身を消さない）IE
bool keepIeBody(uint8_t id, const uint8_t* body, uint8_t len) {
  switch (id) {
    case ie::kSupportedRates: case ie::kDsParameter: case ie::kTim: case ie::kCountry:
    case ie::kBssLoad: case ie::kErp: case ie::kHtCapabilities: case ie::kRsn:
    case ie::kExtendedRates: case ie::kHtOperation: case ie::kExtendedCapabilities:
      return true;
    case ie::kExtension:
      return len >= 1 && (body[0] == ie::kExtHeCapabilities || body[0] == ie::kExtHeOperation);
    case ie::kVendorSpecific:
      return isMicrosoftVendor(body, len, kMsTypeWpa) || isMicrosoftVendor(body, len, kMsTypeWmm);
    default:
      return false;
  }
}

}  // namespace

bool parseBeacon(const uint8_t* frame, size_t len, ApInfo& out) {
  const FrameHeader h = parseFrameHeader(frame, len);
  if (!isBeaconOrProbeResponse(h) || len < h.headerLength + kFixedFields) return false;

  out = ApInfo{};
  std::memcpy(out.bssid, h.addr3, sizeof(out.bssid));

  const uint8_t* body = frame + h.headerLength;
  const bool privacy = (le16(body + 10) & kCapabilityPrivacy) != 0;
  RsnInfo rsn;
  bool wpa1 = false;
  uint8_t htPrimary = 0;

  const uint8_t* p = body + kFixedFields;
  const uint8_t* end = frame + len;
  while (p + 2 <= end) {
    const uint8_t id = p[0];
    const uint8_t ieLen = p[1];
    const uint8_t* v = p + 2;
    if (v + ieLen > end) break;  // コピーの上限で切れた IE

    switch (id) {
      case ie::kSsid: {
        const size_t n = ieLen < kSsidMax ? ieLen : kSsidMax;
        bool allZero = true;
        for (size_t i = 0; i < n; ++i) {
          if (v[i] != 0) allZero = false;
        }
        if (!allZero) {  // 長さ 0 や全部 0 は非公開 SSID
          std::memcpy(out.ssid, v, n);
          out.ssid[n] = '\0';
        }
        break;
      }
      case ie::kSupportedRates:
      case ie::kExtendedRates:
        parseRates(v, ieLen, out);
        break;
      case ie::kDsParameter:
        if (ieLen >= 1) out.channel = v[0];
        break;
      case ie::kBssLoad:
        if (ieLen >= 5) {
          out.hasBssLoad = true;
          out.bssLoadStations = le16(v);
          out.bssLoadUtil = v[2];
        }
        break;
      case ie::kHtCapabilities:
        out.phyN = true;
        break;
      case ie::kHtOperation:
        if (ieLen >= 2) {
          htPrimary = v[0];
          const uint8_t offset = v[1] & kHtOpSecondaryMask;
          if ((v[1] & kHtOpAnyWidth) != 0) {
            if (offset == kHtOpSecondaryAbove) out.second = SecondChannel::Above;
            if (offset == kHtOpSecondaryBelow) out.second = SecondChannel::Below;
          }
        }
        break;
      case ie::kRsn:
        parseRsn(v, ieLen, rsn);
        break;
      case ie::kVendorSpecific:
        if (isMicrosoftVendor(v, ieLen, kMsTypeWpa)) wpa1 = true;
        break;
      case ie::kExtension:
        if (ieLen >= 1 && v[0] == ie::kExtHeCapabilities) out.phyAx = true;
        break;
      default:
        break;
    }
    p = v + ieLen;
  }

  if (out.channel == 0) out.channel = htPrimary;  // DS が無ければ HT Operation の primary ch
  out.security = decideSecurity(rsn, wpa1, privacy);
  return true;
}

bool anonymizeBeacon(uint8_t* frame, size_t len, uint8_t id) {
  const FrameHeader h = parseFrameHeader(frame, len);
  if (!isBeaconOrProbeResponse(h) || len < h.headerLength + kFixedFields) return false;

  const uint8_t dummy[6] = {0x02, 0x00, 0x00, 0x00, 0x00, id};
  uint8_t* addrs[3] = {frame + 4, frame + 10, frame + 16};
  for (uint8_t* a : addrs) {
    bool broadcast = true;
    for (int i = 0; i < 6; ++i) {
      if (a[i] != 0xFF) broadcast = false;
    }
    if (!broadcast) std::memcpy(a, dummy, sizeof(dummy));
  }

  uint8_t* p = frame + h.headerLength + kFixedFields;
  uint8_t* end = frame + len;
  while (p + 2 <= end) {
    const uint8_t ieId = p[0];
    const uint8_t ieLen = p[1];
    uint8_t* v = p + 2;
    const size_t avail = static_cast<size_t>(end - v);
    const size_t n = ieLen < avail ? ieLen : avail;  // 切れた IE も中身を消す
    if (ieId == ie::kSsid) {
      for (size_t i = 0; i < n; ++i) {
        if (v[i] != 0) v[i] = 'x';
      }
    } else if (n < ieLen || !keepIeBody(ieId, v, ieLen)) {
      std::memset(v, 0, n);
    }
    if (n < ieLen) break;
    p = v + ieLen;
  }
  return true;
}

}  // namespace airscope
