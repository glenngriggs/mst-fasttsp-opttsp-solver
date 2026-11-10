#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

#include "tsp/metric.hpp"
#include "tsp/tour.hpp"

namespace tsp::testing {

/// Every edge has length 1 whatever the vertex ids, so tests can build Tour objects, including
/// invalid ones, without coordinates.
struct UnitMetric {
  [[nodiscard]] std::size_t size() const noexcept {
    return std::numeric_limits<std::size_t>::max();
  }
  [[nodiscard]] double operator()(std::size_t /*i*/, std::size_t /*j*/) const noexcept {
    return 1.0;
  }
};

/// A tour over `order` costed with UnitMetric (its cost is the number of edges).
[[nodiscard]] inline Tour unitTour(std::vector<std::size_t> order) {
  return Tour::fromOrder(std::move(order), UnitMetric{});
}

/// Optimal tour length by enumerating every permutation of vertices 1..n-1. O(n!) reference.
template <Metric M>
[[nodiscard]] double bruteForceOptimum(const M& metric) {
  const std::size_t n = metric.size();
  std::vector<std::size_t> order(n);
  std::iota(order.begin(), order.end(), std::size_t{0});
  if (n < 2) {
    return 0.0;
  }
  double best = kInfinity;
  do {
    best = std::min(best, closedTourLength(std::span<const std::size_t>(order), metric));
  } while (std::next_permutation(order.begin() + 1, order.end()));
  return best;
}

}  // namespace tsp::testing
