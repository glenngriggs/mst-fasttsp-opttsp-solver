#pragma once

#include <cstddef>
#include <string_view>

#include "tsp/distance_matrix.hpp"
#include "tsp/solver.hpp"
#include "tsp/tour.hpp"

namespace tsp {

// Held-Karp DP, O(2^n n^2) time and O(2^n n) memory. best[S][j] is the shortest path from 0
// through exactly S ending at j. Increasing bitmask order finalizes every subset of S before S.
class HeldKarp {
 public:
  // 2^19 subsets x 19 end vertices x 9 bytes is about 90 MB.
  static constexpr std::size_t kMaxVertices = 20;

  explicit HeldKarp(const DistanceMatrix& distances) noexcept : distances_(distances) {}
  explicit HeldKarp(const DistanceMatrix&&) = delete;

  [[nodiscard]] Tour solve();
  [[nodiscard]] const SearchStats& stats() const noexcept { return stats_; }

 private:
  const DistanceMatrix& distances_;
  SearchStats stats_;
};

class HeldKarpSolver final : public Solver {
 public:
  // Ignores the deadline since the DP has no useful partial answer.
  [[nodiscard]] SolveResult solve(const Instance& instance,
                                  const SolveOptions& options) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "heldkarp"; }
};

}  // namespace tsp
