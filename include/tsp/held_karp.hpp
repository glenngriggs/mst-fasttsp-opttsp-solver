#pragma once

#include <cstddef>
#include <string_view>

#include "tsp/distance_matrix.hpp"
#include "tsp/solver.hpp"
#include "tsp/tour.hpp"

namespace tsp {

/// Held-Karp dynamic programme: O(2^n n^2) time, O(2^n n) memory.
///
/// best[S][j] is the shortest path that starts at vertex 0, visits exactly the vertex set S
/// (which excludes 0), and ends at j in S. Subsets are bitmasks processed in increasing numeric
/// order, so every predecessor state is final before it is read. A parent table recovers the
/// tour. Independent of branch and bound, which makes it a strong cross-check for small n.
class HeldKarp {
 public:
  /// 2^19 subsets x 19 end vertices x (8 + 1) bytes is about 90 MB.
  static constexpr std::size_t kMaxVertices = 20;

  /// Keeps a reference to `distances`, which must outlive the object; temporaries are rejected.
  explicit HeldKarp(const DistanceMatrix& distances) noexcept : distances_(distances) {}
  explicit HeldKarp(const DistanceMatrix&&) = delete;

  /// Throws std::invalid_argument if the instance has more than kMaxVertices vertices.
  [[nodiscard]] Tour solve();
  [[nodiscard]] const SearchStats& stats() const noexcept { return stats_; }

 private:
  const DistanceMatrix& distances_;
  SearchStats stats_;
};

class HeldKarpSolver final : public Solver {
 public:
  /// Ignores the deadline: the DP has no meaningful partial answer.
  [[nodiscard]] SolveResult solve(const Instance& instance,
                                  const SolveOptions& options) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "heldkarp"; }
};

}  // namespace tsp
