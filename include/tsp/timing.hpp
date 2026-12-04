#pragma once

#include <chrono>

namespace tsp {

using Milliseconds = std::chrono::duration<double, std::milli>;

// steady_clock, so wall-clock adjustments cannot change a budget.
class Deadline {
 public:
  using Clock = std::chrono::steady_clock;

  [[nodiscard]] static Deadline never() noexcept { return Deadline(Clock::time_point::max()); }
  // A budget beyond the clock's range saturates to never() instead of overflowing.
  [[nodiscard]] static Deadline after(std::chrono::milliseconds budget) noexcept {
    const Clock::time_point now = Clock::now();
    const auto remaining =
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::time_point::max() - now);
    if (budget >= remaining) {
      return never();
    }
    return Deadline(now + budget);
  }

  [[nodiscard]] bool expired() const noexcept {
    return at_ != Clock::time_point::max() && Clock::now() >= at_;
  }

 private:
  explicit Deadline(Clock::time_point at) noexcept : at_(at) {}

  Clock::time_point at_;
};

class Stopwatch {
 public:
  using Clock = std::chrono::steady_clock;

  Stopwatch() noexcept : start_(Clock::now()) {}

  void restart() noexcept { start_ = Clock::now(); }
  [[nodiscard]] Milliseconds elapsed() const noexcept { return Clock::now() - start_; }

 private:
  Clock::time_point start_;
};

}  // namespace tsp
