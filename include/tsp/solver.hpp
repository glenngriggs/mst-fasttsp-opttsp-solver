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
  // Unset means no limit. Construction always finishes, so there is always a tour to return.
  std::optional<std::chrono::milliseconds> timeLimit;

  [[nodiscard]] Deadline startClock() const noexcept {
    return timeLimit ? Deadline::after(*timeLimit) : Deadline::never();
  }
};

struct StageReport {
  std::string name;
  double cost = 0.0;
  Milliseconds elapsed{0.0};
};

struct SearchStats {
  std::uint64_t nodesExpanded = 0;
  std::uint64_t nodesPruned = 0;
  std::optional<double> rootLowerBound;
  bool provenOptimal = false;
};

struct SolveStats {
  std::vector<StageReport> stages;
  std::optional<SearchStats> search;
};

struct SolveResult {
  Tour tour;
  SolveStats stats;
};

// Implementations hold no per-solve state, so one solver can be reused across instances.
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
