#include "tsp/timing.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

namespace tsp {
namespace {

// Timing assertions use budgets of seconds against sleeps of milliseconds, so a loaded machine
// (or a sanitizer build) cannot flip them.
constexpr std::chrono::seconds kLongBudget{30};

TEST(Deadline, NeverDoesNotExpire) {
  EXPECT_FALSE(Deadline::never().expired());
}

TEST(Deadline, ZeroBudgetIsAlreadyExpired) {
  EXPECT_TRUE(Deadline::after(std::chrono::milliseconds(0)).expired());
}

TEST(Deadline, LongBudgetHasNotExpired) {
  EXPECT_FALSE(Deadline::after(kLongBudget).expired());
}

TEST(Deadline, ExpiresAfterBudget) {
  const Deadline deadline = Deadline::after(std::chrono::milliseconds(1));
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  EXPECT_TRUE(deadline.expired());
}

TEST(Deadline, HugeBudgetSaturatesInsteadOfOverflowing) {
  // now + budget would overflow the clock's signed 64-bit nanosecond count (UB under UBSan).
  EXPECT_FALSE(Deadline::after(std::chrono::milliseconds::max()).expired());
  EXPECT_FALSE(Deadline::after(std::chrono::milliseconds(9'223'372'036'854)).expired());
}

TEST(Deadline, NegativeBudgetIsExpired) {
  EXPECT_TRUE(Deadline::after(std::chrono::milliseconds(-5)).expired());
}

TEST(Stopwatch, MeasuresElapsedTime) {
  const Stopwatch stopwatch;
  std::this_thread::sleep_for(std::chrono::milliseconds(15));
  EXPECT_GE(stopwatch.elapsed().count(), 14.0);
}

TEST(Stopwatch, RestartResetsTheStart) {
  const Stopwatch reference;
  Stopwatch stopwatch;
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  stopwatch.restart();
  // Read in this order, the restarted watch is behind by at least the 20 ms sleep however slow
  // the machine is.
  const double sinceRestart = stopwatch.elapsed().count();
  const double sinceConstruction = reference.elapsed().count();
  EXPECT_GE(sinceConstruction - sinceRestart, 19.0);
}

}  // namespace
}  // namespace tsp
