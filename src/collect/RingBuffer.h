#pragma once
// 受信コールバック → 収集タスクの受け渡しに使う、固定スロットのリングバッファ。
// 書く側（生産者）と読む側（消費者）がそれぞれ 1 つだけのときに、ロックなしで使える。
// ハード非依存（native でもテストする）。

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace airscope {

template <typename T, size_t Capacity>
class RingBuffer {
  // 添字の計算（head % Capacity）が 32 ビットの一周をまたいでも続くように 2 のべき乗にする
  static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0, "Capacity は 2 のべき乗");

 public:
  // 書く側：空いているスロットを返す（満杯なら nullptr、捨てた数を 1 増やす）。
  // 書き終わったら commit() を呼ぶ。
  T* acquire() {
    const uint32_t head = head_.load(std::memory_order_relaxed);
    const uint32_t tail = tail_.load(std::memory_order_acquire);
    if (head - tail >= Capacity) {
      dropped_.fetch_add(1, std::memory_order_relaxed);
      return nullptr;
    }
    return &slots_[head % Capacity];
  }
  void commit() { head_.store(head_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }

  // 読む側：いちばん古いスロットを返す（空なら nullptr）。読み終わったら pop() を呼ぶ。
  const T* front() const {
    const uint32_t tail = tail_.load(std::memory_order_relaxed);
    const uint32_t head = head_.load(std::memory_order_acquire);
    if (head == tail) return nullptr;
    return &slots_[tail % Capacity];
  }
  void pop() { tail_.store(tail_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }

  // 読む側：たまっているものを全部捨てる
  void discardAll() { tail_.store(head_.load(std::memory_order_acquire), std::memory_order_release); }

  size_t size() const {
    return head_.load(std::memory_order_acquire) - tail_.load(std::memory_order_acquire);
  }
  uint32_t dropped() const { return dropped_.load(std::memory_order_relaxed); }

 private:
  T slots_[Capacity];
  std::atomic<uint32_t> head_{0};  // 書く側だけが進める
  std::atomic<uint32_t> tail_{0};  // 読む側だけが進める
  std::atomic<uint32_t> dropped_{0};
};

}  // namespace airscope
