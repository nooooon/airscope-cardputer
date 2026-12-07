#pragma once
// キー入力（文字）を操作に変換する純粋関数。
// ハード非依存（Arduino のヘッダーを include しない）。

#include <cstdint>

namespace airscope {

enum class KeyAction : uint8_t {
  None,
  SwitchScreen,  // screenIndex に切り替え先（0 始まり）
  Up,
  Down,
  Left,
  Right,
  Enter,
  Back,
  TogglePause,
  Finder,  // f：AP 探索（AP 一覧で選んでいる AP）
  Ble,     // b：BLE 画面
  Help,    // h：操作ヘルプの表示／閉じる
};

struct KeyEvent {
  KeyAction action = KeyAction::None;
  uint8_t screenIndex = 0;  // action == SwitchScreen のときだけ有効
};

// 数字キーで切り替えられる画面の数（1〜7）
constexpr uint8_t kNumberKeyScreenCount = 7;

// キーボードの文字 1 つを操作に変換する。
KeyEvent mapKey(char c);

// --- キーが押された瞬間の検出 ---
// キーボードは 4 行 × 14 列。押されているキーを 1 ビットずつの集合で表す。
using KeyMask = uint64_t;
constexpr int kKeyRows = 4;
constexpr int kKeyColumns = 14;

// row（0〜3）、col（0〜13）のキーのビット。範囲外なら 0。
KeyMask keyBit(int row, int col);

// 前回は押されておらず、今回押されているキー
inline KeyMask newlyPressed(KeyMask previous, KeyMask current) { return current & ~previous; }

// チャタリングを除いて、押された瞬間のキーを返す。
// 2 回続けて「離れている」と見えたキーだけを次の押下として受け付ける
// （離した直後の接点のばたつきで、1 回の押下が何回にも数えられないように）。
// 起動時に押したままのキーは、一度離すまで数えない。
struct KeyDebouncer {
  KeyMask previous = ~KeyMask{0};  // 前回押されていたキー（起動時は全部押されていたものとする）
  KeyMask armed = 0;               // 次の押下を受け付けるキー

  KeyMask update(KeyMask current) {
    armed |= ~current & ~previous;
    const KeyMask fired = current & armed;
    armed &= ~current;
    previous = current;
    return fired;
  }
};

// Fn を押していないときと押しているときにキーが出すコード（M5Cardputer のキー配列の値）。
// 文字キーは ASCII、特殊キーは USB HID の値。
constexpr uint8_t kKeyCodeEnter = 0x28;
constexpr uint8_t kKeyCodeEscape = 0x29;
constexpr uint8_t kKeyCodeRight = 0x4F;
constexpr uint8_t kKeyCodeLeft = 0x50;
constexpr uint8_t kKeyCodeDown = 0x51;
constexpr uint8_t kKeyCodeUp = 0x52;

// 新しく押された 1 つのキーを操作に変換する。
// normal は Fn なしのコード、fnLayer は Fn ありのコード。
KeyEvent mapKeyPress(uint8_t normal, uint8_t fnLayer, bool fnHeld);

}  // namespace airscope
