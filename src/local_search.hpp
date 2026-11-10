#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace tsp::detail {

/// A move is applied only if it shortens the tour by more than this fraction of the removed
/// length. The margin absorbs floating-point noise so local search cannot cycle on moves whose
/// computed gain is pure rounding error.
inline constexpr double kRelativeGainTolerance = 1e-12;

[[nodiscard]] inline bool improves(double removedLength, double addedLength) noexcept {
  return addedLength < removedLength * (1.0 - kRelativeGainTolerance);
}

/// Checking the clock costs tens of nanoseconds, so local search polls it every 256 steps.
inline constexpr std::size_t kDeadlinePollMask = 255;

/// FIFO of vertices whose neighbourhood changed ("don't-look bits"): each vertex is queued at
/// most once, so a ring buffer of capacity n never overflows.
class WorkQueue {
 public:
  explicit WorkQueue(std::size_t capacity) : buffer_(capacity), queued_(capacity, 0) {}

  void push(std::size_t vertex) {
    if (queued_[vertex] != 0) {
      return;
    }
    queued_[vertex] = 1;
    buffer_[tail_] = vertex;
    tail_ = tail_ + 1 == buffer_.size() ? 0 : tail_ + 1;
    ++size_;
  }

  [[nodiscard]] std::optional<std::size_t> pop() {
    if (size_ == 0) {
      return std::nullopt;
    }
    const std::size_t vertex = buffer_[head_];
    head_ = head_ + 1 == buffer_.size() ? 0 : head_ + 1;
    --size_;
    queued_[vertex] = 0;
    return vertex;
  }

 private:
  std::vector<std::size_t> buffer_;
  std::vector<std::uint8_t> queued_;
  std::size_t head_ = 0;
  std::size_t tail_ = 0;
  std::size_t size_ = 0;
};

}  // namespace tsp::detail
