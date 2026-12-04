#include "ap_table.h"

#include <algorithm>
#include <cstring>

namespace airscope {

namespace {

int findByBssid(const ApTable& table, const uint8_t* bssid) {
  for (int i = 0; i < table.count; ++i) {
    if (std::memcmp(table.aps[i].bssid, bssid, sizeof(table.aps[i].bssid)) == 0) {
      return i;
    }
  }
  return -1;
}

int findWeakest(const ApTable& table) {
  int weakest = -1;
  for (int i = 0; i < table.count; ++i) {
    if (weakest < 0 || table.aps[i].rssi < table.aps[weakest].rssi) {
      weakest = i;
    }
  }
  return weakest;
}

void removeExpired(ApTable& table, uint32_t scanIndex) {
  uint8_t kept = 0;
  for (uint8_t i = 0; i < table.count; ++i) {
    const bool expired = scanIndex - table.aps[i].lastSeenScan >= params::kApExpireScans;
    if (!expired) {
      if (kept != i) {
        table.aps[kept] = table.aps[i];
      }
      ++kept;
    }
  }
  table.count = kept;
}

}  // namespace

void mergeScan(ApTable& table, const ApInfo* scan, size_t scanCount, uint32_t scanIndex) {
  for (size_t i = 0; i < scanCount; ++i) {
    ApInfo entry = scan[i];
    entry.lastSeenScan = scanIndex;

    const int existing = findByBssid(table, entry.bssid);
    if (existing >= 0) {
      table.aps[existing] = entry;
    } else if (table.count < params::kMaxAps) {
      table.aps[table.count++] = entry;
    } else {
      const int weakest = findWeakest(table);
      if (weakest >= 0 && entry.rssi > table.aps[weakest].rssi) {
        table.aps[weakest] = entry;
      }
    }
  }
  removeExpired(table, scanIndex);
}

size_t sortIndices(const ApTable& table, SortMode mode, uint8_t* out) {
  const size_t n = table.count;
  for (size_t i = 0; i < n; ++i) {
    out[i] = static_cast<uint8_t>(i);
  }
  const ApInfo* aps = table.aps;
  if (mode == SortMode::Rssi) {
    std::sort(out, out + n, [aps](uint8_t a, uint8_t b) {
      if (aps[a].rssi != aps[b].rssi) return aps[a].rssi > aps[b].rssi;
      if (aps[a].channel != aps[b].channel) return aps[a].channel < aps[b].channel;
      return a < b;
    });
  } else {
    std::sort(out, out + n, [aps](uint8_t a, uint8_t b) {
      if (aps[a].channel != aps[b].channel) return aps[a].channel < aps[b].channel;
      if (aps[a].rssi != aps[b].rssi) return aps[a].rssi > aps[b].rssi;
      return a < b;
    });
  }
  return n;
}

}  // namespace airscope
