#include "ble_adv.h"

namespace airscope {

namespace {

uint16_t readLe16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

void addUuid(BleAdvInfo& out, uint16_t uuid) {
  for (uint8_t i = 0; i < out.serviceUuidCount; ++i) {
    if (out.serviceUuids[i] == uuid) return;
  }
  if (out.serviceUuidCount < kMaxBleServiceUuids) out.serviceUuids[out.serviceUuidCount++] = uuid;
}

bool hasUuid(const BleAdvInfo& info, uint16_t uuid) {
  for (uint8_t i = 0; i < info.serviceUuidCount; ++i) {
    if (info.serviceUuids[i] == uuid) return true;
  }
  return false;
}

// 1 つの AD 構造（type と、長さ n の中身 body）を読む
void readAd(uint8_t type, const uint8_t* body, size_t n, BleAdvInfo& out) {
  switch (type) {
    case ad::kFlags:
      if (n >= 1) {
        out.hasFlags = true;
        out.flags = body[0];
      }
      break;
    case ad::kUuid16Incomplete:
    case ad::kUuid16Complete:
      for (size_t i = 0; i + 1 < n; i += 2) addUuid(out, readLe16(body + i));
      break;
    case ad::kServiceData16:
      if (n >= 2) addUuid(out, readLe16(body));
      break;
    case ad::kTxPower:
      if (n >= 1) {
        out.hasTxPower = true;
        out.txPower = static_cast<int8_t>(body[0]);
      }
      break;
    case ad::kManufacturer:
      if (n >= 2 && !out.hasCompany) {
        out.hasCompany = true;
        out.companyId = readLe16(body);
        if (out.companyId == company::kApple && n >= 3) {
          out.hasAppleType = true;
          out.appleType = body[2];
        }
      }
      break;
    default:
      break;  // ほかの AD（機器名など）は読まない
  }
}

}  // namespace

bool parseAdvertisement(const uint8_t* data, size_t len, BleAdvInfo& out) {
  out = BleAdvInfo{};
  if (data == nullptr) return len == 0;
  size_t pos = 0;
  while (pos < len) {
    const size_t adLen = data[pos];  // type の 1 バイト＋中身
    if (adLen == 0) return true;     // 残りは埋め草
    if (adLen > len - pos - 1) return false;  // データの外にはみ出している
    readAd(data[pos + 1], data + pos + 2, adLen - 1, out);
    pos += 1 + adLen;
  }
  return true;
}

BleKind classifyBle(const BleAdvInfo& info) {
  // 探す・タグ
  if (hasUuid(info, uuid16::kTileA) || hasUuid(info, uuid16::kTileB) ||
      hasUuid(info, uuid16::kSamsungSmartTag)) {
    return BleKind::Tracker;
  }
  const bool apple = info.hasCompany && info.companyId == company::kApple;
  if (apple && info.hasAppleType && info.appleType == apple::kFindMy) return BleKind::Tracker;
  // ビーコン
  if (hasUuid(info, uuid16::kEddystone)) return BleKind::Beacon;
  if (apple && info.hasAppleType && info.appleType == apple::kIBeacon) return BleKind::Beacon;
  // メーカー
  if (apple) return BleKind::AppleDevice;
  if (hasUuid(info, uuid16::kGoogleFastPair)) return BleKind::Google;
  if (info.hasCompany) {
    switch (info.companyId) {
      case company::kMicrosoft: return BleKind::Microsoft;
      case company::kGoogle: return BleKind::Google;
      case company::kSamsung: return BleKind::Samsung;
      default: return BleKind::OtherMaker;
    }
  }
  return BleKind::Unknown;
}

}  // namespace airscope
