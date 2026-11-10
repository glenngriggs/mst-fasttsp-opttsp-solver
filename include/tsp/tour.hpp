#pragma once

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include "tsp/metric.hpp"

namespace tsp {

/// Length of the closed walk order[0] -> order[1] -> ... -> order.back() -> order[0].
template <Metric M>
[[nodiscard]] double closedTourLength(std::span<const std::size_t> order, const M& metric) {
  if (order.size() < 2) {
    return 0.0;
  }
  double total = 0.0;
  for (std::size_t i = 0; i + 1 < order.size(); ++i) {
    total += metric(order[i], order[i + 1]);
  }
  return total + metric(order.back(), order.front());
}

/// A Hamiltonian cycle stored as a vertex order plus its cached length.
///
/// The order is kept in canonical rotation: if vertex 0 is present it is always first, which is
/// also the required output format. The cost is always computed from a metric (fromOrder(),
/// recomputeCost()), never supplied by the caller, so it cannot disagree with the order.
class Tour {
 public:
  Tour() = default;

  template <Metric M>
  [[nodiscard]] static Tour fromOrder(std::vector<std::size_t> order, const M& metric) {
    Tour tour(std::move(order));
    tour.recomputeCost(metric);
    return tour;
  }

  [[nodiscard]] const std::vector<std::size_t>& order() const noexcept { return order_; }
  [[nodiscard]] double cost() const noexcept { return cost_; }
  [[nodiscard]] std::size_t size() const noexcept { return order_.size(); }
  [[nodiscard]] bool empty() const noexcept { return order_.empty(); }

  template <Metric M>
  double recomputeCost(const M& metric) {
    cost_ = closedTourLength(std::span<const std::size_t>(order_), metric);
    return cost_;
  }

  /// True if the order is a permutation of [0, vertexCount) starting at vertex 0.
  [[nodiscard]] bool isValid(std::size_t vertexCount) const;

  /// Throws std::invalid_argument explaining why the tour is not valid for `vertexCount`.
  void validate(std::size_t vertexCount) const;

 private:
  /// Stores `order` rotated so that vertex 0 comes first; the cost is set by the caller.
  explicit Tour(std::vector<std::size_t> order);

  /// Returns nullptr when valid, otherwise a static description of the first violation.
  [[nodiscard]] const char* findViolation(std::size_t vertexCount) const;

  std::vector<std::size_t> order_;
  double cost_ = 0.0;
};

}  // namespace tsp
