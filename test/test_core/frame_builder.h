#pragma once
// テスト用に 802.11 フレームのバイト列を組み立てる。MAC アドレスはダミー値。

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

struct FrameBuilder {
  uint8_t buf[512] = {};
  size_t len = 0;

  void put(uint8_t b) { buf[len++] = b; }
  void put(std::initializer_list<uint8_t> bytes) {
    for (uint8_t b : bytes) put(b);
  }
  void putMac(uint8_t id) { put({0x02, 0x00, 0x00, 0x00, 0x00, id}); }
  void putBroadcast() { put({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}); }

  // ビーコンのヘッダー（24）＋固定部（12）。privacy で暗号化ビットを立てる
  void beaconHeader(uint8_t bssidId, bool privacy) {
    put({0x80, 0x00, 0x00, 0x00});  // FC（ビーコン）、Duration
    putBroadcast();
    putMac(bssidId);
    putMac(bssidId);
    put({0x10, 0x00});                                      // Sequence
    put({0, 0, 0, 0, 0, 0, 0, 0});                          // Timestamp
    put({0x64, 0x00});                                      // Beacon Interval
    put({static_cast<uint8_t>(privacy ? 0x11 : 0x01), 0x04});  // Capability（ESS、Privacy）
  }
  void ie(uint8_t id, std::initializer_list<uint8_t> body) {
    put(id);
    put(static_cast<uint8_t>(body.size()));
    put(body);
  }
  void ssid(const char* s) {
    const size_t n = std::strlen(s);
    put(0);
    put(static_cast<uint8_t>(n));
    for (size_t i = 0; i < n; ++i) put(static_cast<uint8_t>(s[i]));
  }
};
