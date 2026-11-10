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

/// Exact TSP by depth-first branch and bound over tours that start at vertex 0.
///
/// A node is a fixed prefix path[0..depth). Its lower bound is
///   cost(prefix) + MST(unvisited) + min d(path[0], unvisited) + min d(path[depth-1], unvisited)
/// which is valid because the rest of any completion is a Hamiltonian path through the unvisited
/// vertices (weight >= their MST) plus one edge back to each end of the prefix.
///
/// - The incumbent starts from a heuristic tour, so pruning is effective from the first node.
/// - Children are visited nearest-first; once prefix + edge reaches the incumbent the remaining
///   (longer) children are cut off together.
/// - The MST bound reuses the generic PrimMst over a SubsetMetric view of the distance matrix.
/// - Scratch space (path, per-depth candidate buffers, Prim buffers) is reused across nodes and
///   solves; candidate buffers grow only when the search first reaches a new depth, so memory
///   is proportional to how deep the search goes rather than n^2.
/// - The deadline is checked before every bound evaluation. A node costs O((n - depth)^2), so
///   one clock read per node is negligible and the search stops within one node of the deadline.
///
/// Works on a DistanceMatrix rather than any Metric: every pair is read many times, so the
/// solver always wants the precomputed matrix. It keeps a reference to the matrix, which must
/// outlive the object; binding a temporary is rejected at compile time.
class BranchAndBound {
 public:
  explicit BranchAndBound(const DistanceMatrix& distances) noexcept : distances_(distances) {}
  explicit BranchAndBound(const DistanceMatrix&&) = delete;

  /// Returns the best tour found, never worse than `initial`. The result is optimal unless the
  /// deadline expired, which stats().provenOptimal reports.
  [[nodiscard]] Tour solve(const Tour& initial, const Deadline& deadline = Deadline::never());

  [[nodiscard]] const SearchStats& stats() const noexcept { return stats_; }

 private:
  struct Candidate {
    std::size_t index;  ///< Position in path_ of the unvisited vertex.
    double distance;    ///< Edge length from the current prefix end.
  };

  void search(std::size_t depth, double prefixCost);
  [[nodiscard]] double lowerBound(std::size_t depth, double prefixCost);
  [[nodiscard]] bool outOfTime();
  /// Start of depth `depth`'s block in candidates_ (see below).
  [[nodiscard]] std::size_t candidateOffset(std::size_t depth) const noexcept;

  const DistanceMatrix& distances_;
  std::vector<std::size_t> path_;
  std::vector<std::size_t> bestPath_;
  double bestCost_ = 0.0;
  /// Children of the node at depth d (1 <= d < n) live in a block of n - d entries; the blocks
  /// for depths 1, 2, ... are packed back to back and appended the first time a depth is reached
  /// (at most n (n - 1) / 2 entries).
  std::vector<Candidate> candidates_;
  PrimMst prim_;
  SearchStats stats_;
  Deadline deadline_ = Deadline::never();
  bool timedOut_ = false;
};

/// Solver wrapper: seeds with a heuristic solver, builds the distance matrix, runs the search.
/// The time limit starts before seeding; if it has run out by the time the seed is ready, the
/// O(n^2) matrix is not built and the seed is returned unproven.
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
