#pragma once

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include "tsp/metric.hpp"

namespace tsp {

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

// Vertex 0, if present, is always first. The cost is always computed from a metric, never
// passed in, so it cannot disagree with the order.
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

  [[nodiscard]] bool isValid(std::size_t vertexCount) const;

  void validate(std::size_t vertexCount) const;

 private:
  // Rotates vertex 0 to the front. The caller sets the cost.
  explicit Tour(std::vector<std::size_t> order);

  [[nodiscard]] const char* findViolation(std::size_t vertexCount) const;

  std::vector<std::size_t> order_;
  double cost_ = 0.0;
};

}  // namespace tsp
