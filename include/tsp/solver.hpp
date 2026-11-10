#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "tsp/instance.hpp"
#include "tsp/timing.hpp"
#include "tsp/tour.hpp"

namespace tsp {

struct SolveOptions {
  /// Time budget for improving a tour; unset means no limit. Construction always runs to
  /// completion, so a solver always has a valid tour to return. A pipeline starts the clock once
  /// its constructor has finished; branch and bound starts it before seeding, so the budget
  /// covers seeding, the distance matrix and the tree search.
  std::optional<std::chrono::milliseconds> timeLimit;

  /// A deadline `timeLimit` from now, or never() without a limit.
  [[nodiscard]] Deadline startClock() const noexcept {
    return timeLimit ? Deadline::after(*timeLimit) : Deadline::never();
  }
};

/// Cost and time of one stage of a solve (construction, one improver, an exact search, ...).
struct StageReport {
  std::string name;
  double cost = 0.0;
  Milliseconds elapsed{0.0};
};

/// Counters reported by the exact solvers.
struct SearchStats {
  std::uint64_t nodesExpanded = 0;  ///< Search nodes whose children were generated.
  std::uint64_t nodesPruned = 0;    ///< Search nodes cut off by the bound.
  std::optional<double> rootLowerBound;
  bool provenOptimal = false;  ///< False when the search was interrupted by the deadline.
};

struct SolveStats {
  std::vector<StageReport> stages;
  std::optional<SearchStats> search;
};

struct SolveResult {
  Tour tour;
  SolveStats stats;
};

/// A complete TSP algorithm: instance in, valid tour out. Implementations hold no per-solve
/// state, so solve() is const and one solver may be reused across instances.
class Solver {
 public:
  Solver() = default;
  Solver(const Solver&) = delete;
  Solver& operator=(const Solver&) = delete;
  Solver(Solver&&) = delete;
  Solver& operator=(Solver&&) = delete;
  virtual ~Solver() = default;

  [[nodiscard]] virtual SolveResult solve(const Instance& instance,
                                          const SolveOptions& options) const = 0;
  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

}  // namespace tsp
