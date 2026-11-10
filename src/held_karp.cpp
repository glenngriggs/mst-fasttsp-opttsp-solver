#include "tsp/held_karp.hpp"

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "tsp/metric.hpp"

namespace tsp {
namespace {

void requireSupportedSize(std::size_t n) {
  if (n > HeldKarp::kMaxVertices) {
    throw std::invalid_argument("Held-Karp supports at most " +
                                std::to_string(HeldKarp::kMaxVertices) + " vertices, got " +
                                std::to_string(n));
  }
}

}  // namespace

Tour HeldKarp::solve() {
  const std::size_t n = distances_.size();
  requireSupportedSize(n);
  stats_ = SearchStats{};
  stats_.provenOptimal = true;
  if (n <= 3) {
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t{0});
    return Tour::fromOrder(std::move(order), distances_);
  }

  // Vertex v in 1..n-1 is bit v - 1; state (subset, end) lives at subset * m + end, so the inner
  // loop over predecessors reads one contiguous row.
  const std::size_t m = n - 1;
  const std::size_t subsetCount = std::size_t{1} << m;
  const auto state = [m](std::size_t subset, std::size_t end) { return subset * m + end; };
  const auto bit = [](std::size_t index) { return std::size_t{1} << index; };
  std::vector<double> best(subsetCount * m, kInfinity);
  std::vector<std::uint8_t> parent(subsetCount * m, 0);

  for (std::size_t end = 0; end < m; ++end) {
    best[state(bit(end), end)] = distances_(0, end + 1);
  }
  for (std::size_t subset = 1; subset < subsetCount; ++subset) {
    for (std::size_t end = 0; end < m; ++end) {
      if ((subset & bit(end)) == 0 || subset == bit(end)) {
        continue;
      }
      const std::size_t rest = subset ^ bit(end);
      double bestLength = kInfinity;
      std::size_t bestPrevious = 0;
      for (std::size_t previous = 0; previous < m; ++previous) {
        if ((rest & bit(previous)) == 0) {
          continue;
        }
        const double length = best[state(rest, previous)] + distances_(previous + 1, end + 1);
        if (length < bestLength) {
          bestLength = length;
          bestPrevious = previous;
        }
      }
      best[state(subset, end)] = bestLength;
      parent[state(subset, end)] = static_cast<std::uint8_t>(bestPrevious);
      ++stats_.nodesExpanded;
    }
  }

  const std::size_t all = subsetCount - 1;
  std::size_t end = 0;
  double bestCycle = kInfinity;
  for (std::size_t candidate = 0; candidate < m; ++candidate) {
    const double cycle = best[state(all, candidate)] + distances_(candidate + 1, 0);
    if (cycle < bestCycle) {
      bestCycle = cycle;
      end = candidate;
    }
  }

  // Walk the parent pointers back from the full set, then reverse into tour order.
  std::vector<std::size_t> order;
  order.reserve(n);
  for (std::size_t subset = all;;) {
    order.push_back(end + 1);
    if (subset == bit(end)) {
      break;
    }
    const std::size_t previous = parent[state(subset, end)];
    subset ^= bit(end);
    end = previous;
  }
  order.push_back(0);
  std::reverse(order.begin(), order.end());
  return Tour::fromOrder(std::move(order), distances_);
}

SolveResult HeldKarpSolver::solve(const Instance& instance, const SolveOptions& /*options*/) const {
  SolveResult result;
  const Stopwatch stopwatch;
  requireSupportedSize(instance.size());  // Fail before allocating the matrix.
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  HeldKarp dp(distances);
  result.tour = dp.solve();
  result.stats.stages.push_back({"held-karp", result.tour.cost(), stopwatch.elapsed()});
  result.stats.search = dp.stats();
  return result;
}

}  // namespace tsp
