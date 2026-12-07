#include "ble_stats.h"

#include <cstring>

namespace airscope {

namespace {
uint32_t age(uint32_t nowMs, uint32_t lastMs) { return static_cast<uint32_t>(nowMs - lastMs); }
}  // namespace

void noteBleAdvertisement(BleDeviceTable& table, const uint8_t* addr, uint8_t addrType, int8_t rssi,
                          BleKind kind, uint32_t nowMs) {
  if (addr == nullptr) return;
  for (uint16_t i = 0; i < table.count; ++i) {
    BleDevice& d = table.devices[i];
    if (d.addrType != addrType || std::memcmp(d.addr, addr, sizeof(d.addr)) != 0) continue;
    d.rssi = rssi;
    d.lastMs = nowMs;
    ++d.advCount;
    if (kind != BleKind::Unknown) d.kind = kind;
    return;
  }
  BleDevice* slot = nullptr;
  if (table.count < params::kBleMaxDevices) {
    slot = &table.devices[table.count++];
  } else {
    slot = &table.devices[0];
    for (uint16_t i = 1; i < table.count; ++i) {
      if (age(nowMs, table.devices[i].lastMs) > age(nowMs, slot->lastMs)) slot = &table.devices[i];
    }
  }
  std::memcpy(slot->addr, addr, sizeof(slot->addr));
  slot->addrType = addrType;
  slot->kind = kind;
  slot->rssi = rssi;
  slot->lastMs = nowMs;
  slot->advCount = 1;
}

void expireBleDevices(BleDeviceTable& table, uint32_t nowMs) {
  uint16_t kept = 0;
  for (uint16_t i = 0; i < table.count; ++i) {
    if (age(nowMs, table.devices[i].lastMs) >= params::kBleExpireMs) continue;
    if (kept != i) table.devices[kept] = table.devices[i];
    ++kept;
  }
  table.count = kept;
}

size_t bleRssiBucket(int8_t rssi) {
  for (size_t i = 0; i < params::kBleRssiBucketCount - 1; ++i) {
    if (rssi >= params::kBleRssiEdges[i]) return i;
  }
  return params::kBleRssiBucketCount - 1;
}

void BleRate::update(uint32_t nowMs) {
  if (!started) {
    started = true;
    windowStartMs = nowMs;
    windowCount = 0;
    return;
  }
  // 終わった区間を平均に入れる（何区間も空いたら、空の区間を 0 として入れる）
  constexpr uint32_t kMaxCatchUp = 10;  // それ以上空いたら 0 に寄せきったものとする
  uint32_t passed = age(nowMs, windowStartMs) / params::kBleRateWindowMs;
  if (passed == 0) return;
  const float scale = 1000.0f / static_cast<float>(params::kBleRateWindowMs);
  for (uint32_t i = 0; i < passed && i < kMaxCatchUp; ++i) {
    const float sample = static_cast<float>(i == 0 ? windowCount : 0) * scale;
    perSec = hasValue ? perSec + params::kBleRateAlpha * (sample - perSec) : sample;
    hasValue = true;
  }
  if (passed > kMaxCatchUp) perSec = 0.0f;
  windowStartMs += passed * params::kBleRateWindowMs;
  windowCount = 0;
}

void BleRate::note(uint32_t nowMs) {
  update(nowMs);
  ++windowCount;
}

void summarizeBle(const BleDeviceTable& table, const BleRate& rate, BleSummary& out) {
  out = BleSummary{};
  out.devices = table.count;
  out.hasRate = rate.hasValue;
  out.advPerSec = rate.perSec;
  for (uint16_t i = 0; i < table.count; ++i) {
    const BleDevice& d = table.devices[i];
    ++out.rssiBuckets[bleRssiBucket(d.rssi)];
    const size_t k = static_cast<size_t>(d.kind);
    if (k < kBleKindCount) ++out.kinds[k];
  }
}

}  // namespace airscope
