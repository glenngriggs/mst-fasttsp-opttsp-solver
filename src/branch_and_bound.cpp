#include "tsp/branch_and_bound.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "tsp/metric.hpp"

namespace tsp {

// Pruning compares the bound with the incumbent exactly (bound >= incumbent). Rounding in either
// value can only decide a node whose true bound is within rounding error of the incumbent, so it
// changes the optimum found by at most that much, far below the two-decimal output.

Tour BranchAndBound::solve(const Tour& initial, const Deadline& deadline) {
  const std::size_t n = distances_.size();
  initial.validate(n);
  stats_ = SearchStats{};
  bestPath_ = initial.order();
  bestCost_ = closedTourLength(std::span<const std::size_t>(bestPath_), distances_);

  if (n <= 3) {
    // Every tour on three or fewer vertices is the same cycle.
    stats_.rootLowerBound = bestCost_;
    stats_.provenOptimal = true;
    return Tour::fromOrder(std::move(bestPath_), distances_);
  }

  deadline_ = deadline;
  timedOut_ = false;
  if (!outOfTime()) {
    path_ = bestPath_;
    candidates_.clear();
    stats_.rootLowerBound = lowerBound(1, 0.0);
    search(1, 0.0);
  }
  stats_.provenOptimal = !timedOut_;
  return Tour::fromOrder(std::move(bestPath_), distances_);
}

void BranchAndBound::search(std::size_t depth, double prefixCost) {
  const std::size_t n = path_.size();
  if (depth == n) {
    const double total = prefixCost + distances_(path_[n - 1], path_[0]);
    if (total < bestCost_) {
      bestCost_ = total;
      bestPath_ = path_;
    }
    return;
  }
  if (outOfTime()) {
    return;
  }
  if (lowerBound(depth, prefixCost) >= bestCost_) {
    ++stats_.nodesPruned;
    return;
  }
  ++stats_.nodesExpanded;

  const std::size_t first = candidateOffset(depth);
  const std::size_t count = n - depth;
  if (candidates_.size() < first + count) {
    candidates_.resize(first + count);  // First visit to this depth.
  }
  const std::span<Candidate> children(candidates_.data() + first, count);
  const std::span<const double> fromPrefixEnd = distances_.row(path_[depth - 1]);
  for (std::size_t i = depth; i < n; ++i) {
    children[i - depth] = {i, fromPrefixEnd[path_[i]]};
  }
  std::sort(children.begin(), children.end(),
            [](const Candidate& lhs, const Candidate& rhs) { return lhs.distance < rhs.distance; });

  for (std::size_t rank = 0; rank < count; ++rank) {
    // A copy, not a reference: deeper calls may grow candidates_ and move its storage.
    const Candidate child = candidates_[first + rank];
    if (prefixCost + child.distance >= bestCost_) {
      stats_.nodesPruned += count - rank;  // The rest are no shorter.
      break;
    }
    std::swap(path_[depth], path_[child.index]);
    search(depth + 1, prefixCost + child.distance);
    std::swap(path_[depth], path_[child.index]);
  }
}

double BranchAndBound::lowerBound(std::size_t depth, double prefixCost) {
  const std::span<const std::size_t> unvisited(path_.data() + depth, path_.size() - depth);
  const std::span<const double> fromStart = distances_.row(path_[0]);
  const std::span<const double> fromEnd = distances_.row(path_[depth - 1]);
  double toStart = kInfinity;
  double toEnd = kInfinity;
  for (const std::size_t vertex : unvisited) {
    toStart = std::min(toStart, fromStart[vertex]);
    toEnd = std::min(toEnd, fromEnd[vertex]);
  }
  const double spanningWeight = prim_.weight(SubsetMetric<DistanceMatrix>(distances_, unvisited));
  return prefixCost + toStart + toEnd + spanningWeight;
}

bool BranchAndBound::outOfTime() {
  timedOut_ = timedOut_ || deadline_.expired();
  return timedOut_;
}

std::size_t BranchAndBound::candidateOffset(std::size_t depth) const noexcept {
  // Blocks for depths 1 .. depth - 1 come first: (n - 1) + (n - 2) + ... + (n - (depth - 1)).
  const std::size_t n = path_.size();
  const std::size_t before = depth - 1;
  return before * n - before * (before + 1) / 2;
}

BranchAndBoundSolver::BranchAndBoundSolver(std::unique_ptr<Solver> seeder)
    : seeder_(std::move(seeder)) {
  if (!seeder_) {
    throw std::invalid_argument("BranchAndBoundSolver requires a seeding solver");
  }
}

SolveResult BranchAndBoundSolver::solve(const Instance& instance,
                                        const SolveOptions& options) const {
  const Deadline deadline = options.startClock();
  SolveResult seed = seeder_->solve(instance, options);
  SolveResult result;
  for (StageReport& stage : seed.stats.stages) {
    stage.name = "seed " + stage.name;
    result.stats.stages.push_back(std::move(stage));
  }

  result.stats.search = SearchStats{};
  if (deadline.expired()) {
    result.tour = std::move(seed.tour);
    return result;
  }

  Stopwatch stopwatch;
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  result.stats.stages.push_back({"distance matrix", seed.tour.cost(), stopwatch.elapsed()});

  stopwatch.restart();
  BranchAndBound search(distances);
  result.tour = search.solve(seed.tour, deadline);
  result.stats.stages.push_back({"branch and bound", result.tour.cost(), stopwatch.elapsed()});
  result.stats.search = search.stats();
  return result;
}

}  // namespace tsp
