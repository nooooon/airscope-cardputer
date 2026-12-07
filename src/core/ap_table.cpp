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

// 表が満杯のときに入れ替える AP を選ぶ。
// 今回のスキャンで見えていない AP があれば、最も長く見えていないもの（同じなら弱いもの）。
// 全部が今回見えているなら、最も弱いもの。
int findReplaceable(const ApTable& table, uint32_t scanIndex) {
  int stale = -1;
  int weakest = -1;
  for (int i = 0; i < table.count; ++i) {
    const ApInfo& ap = table.aps[i];
    if (ap.lastSeenScan != scanIndex) {
      // 番号が一周しても比べられるよう、見えなかった回数（差）で比べる
      const uint32_t age = scanIndex - ap.lastSeenScan;
      const uint32_t staleAge = stale < 0 ? 0 : scanIndex - table.aps[stale].lastSeenScan;
      if (stale < 0 || age > staleAge || (age == staleAge && ap.rssi < table.aps[stale].rssi)) {
        stale = i;
      }
    }
    if (weakest < 0 || ap.rssi < table.aps[weakest].rssi) {
      weakest = i;
    }
  }
  return stale >= 0 ? stale : weakest;
}

}  // namespace

int findAp(const ApTable& table, const uint8_t* bssid) { return findByBssid(table, bssid); }

void expireAps(ApTable& table, uint32_t round) {
  uint8_t kept = 0;
  for (uint8_t i = 0; i < table.count; ++i) {
    const bool expired = round - table.aps[i].lastSeenScan >= params::kApExpireScans;
    if (!expired) {
      if (kept != i) {
        table.aps[kept] = table.aps[i];
      }
      ++kept;
    }
  }
  table.count = kept;
}

void upsertAp(ApTable& table, const ApInfo& ap, uint32_t round, bool updateRssi) {
  ApInfo entry = ap;
  entry.lastSeenScan = round;

  const int existing = findByBssid(table, entry.bssid);
  if (existing >= 0) {
    if (!updateRssi) {
      entry.rssi = table.aps[existing].rssi;
    }
    entry.traffic = table.aps[existing].traffic;
    table.aps[existing] = entry;
  } else if (table.count < params::kMaxAps) {
    table.aps[table.count++] = entry;
  } else {
    const int target = findReplaceable(table, round);
    const ApInfo& victim = table.aps[target];
    // 今回見えていない AP なら無条件に、今回見えている AP なら新しい方が強いときだけ入れ替える
    if (victim.lastSeenScan != round || entry.rssi > victim.rssi) {
      table.aps[target] = entry;
    }
  }
}

void mergeScan(ApTable& table, const ApInfo* scan, size_t scanCount, uint32_t scanIndex) {
  // 先に期限切れの AP を消して、今回見えた AP の枠を空ける
  expireAps(table, scanIndex);
  for (size_t i = 0; i < scanCount; ++i) {
    upsertAp(table, scan[i], scanIndex);
  }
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
