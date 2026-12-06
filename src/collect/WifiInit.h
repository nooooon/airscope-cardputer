#pragma once
// Wi-Fi を STA モード（未接続）で起動する共通処理。国設定は日本（ch1〜13）。
// 接続はしないので、これだけでは何も送信しない。

namespace airscope {

// tag はログの見出し（例："RX"）。失敗したら false。
bool initWifiStation(const char* tag);

}  // namespace airscope
