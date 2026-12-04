#pragma once

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "tsp/distance_matrix.hpp"
#include "tsp/mst.hpp"
#include "tsp/solver.hpp"
#include "tsp/timing.hpp"
#include "tsp/tour.hpp"

namespace tsp {

// Exact TSP by depth-first branch and bound over tours starting at vertex 0. A node with prefix
// path[0..depth) is bounded by cost(prefix) + MST(unvisited) + the cheapest edge from each end
// of the prefix into the unvisited set, since any completion is a path through those vertices
// plus one edge back to each end. Holds a reference to the matrix, which must outlive it.
class BranchAndBound {
 public:
  explicit BranchAndBound(const DistanceMatrix& distances) noexcept : distances_(distances) {}
  explicit BranchAndBound(const DistanceMatrix&&) = delete;

  // Never worse than `initial`. Optimal unless the deadline expired (see stats().provenOptimal).
  [[nodiscard]] Tour solve(const Tour& initial, const Deadline& deadline = Deadline::never());

  [[nodiscard]] const SearchStats& stats() const noexcept { return stats_; }

 private:
  struct Candidate {
    std::size_t index;  // position in path_
    double distance;
  };

  void search(std::size_t depth, double prefixCost);
  [[nodiscard]] double lowerBound(std::size_t depth, double prefixCost);
  [[nodiscard]] bool outOfTime();
  [[nodiscard]] std::size_t candidateOffset(std::size_t depth) const noexcept;

  const DistanceMatrix& distances_;
  std::vector<std::size_t> path_;
  std::vector<std::size_t> bestPath_;
  double bestCost_ = 0.0;
  // Children at depth d use a block of n - d entries. Blocks are packed by depth and appended
  // the first time a depth is reached, so memory grows with search depth, not n^2.
  std::vector<Candidate> candidates_;
  PrimMst prim_;
  SearchStats stats_;
  Deadline deadline_ = Deadline::never();
  bool timedOut_ = false;
};

// The time limit covers seeding too. If it runs out before the seed is ready, the matrix is
// never built and the seed is returned unproven.
class BranchAndBoundSolver final : public Solver {
 public:
  explicit BranchAndBoundSolver(std::unique_ptr<Solver> seeder);

  [[nodiscard]] SolveResult solve(const Instance& instance,
                                  const SolveOptions& options) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "bnb"; }

 private:
  std::unique_ptr<Solver> seeder_;
};

}  // namespace tsp
