#pragma once

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <string_view>
#include <utility>
#include <vector>

#include "tsp/instance.hpp"
#include "tsp/metric.hpp"
#include "tsp/tour.hpp"

namespace tsp {

namespace detail {

[[nodiscard]] inline std::vector<std::size_t> identityOrder(std::size_t n) {
  std::vector<std::size_t> order(n);
  std::iota(order.begin(), order.end(), std::size_t{0});
  return order;
}

// Caches edge lengths and shares d(order[i], v) between the two edges at order[i], so scanning
// m positions costs m distance evaluations instead of 3m. The sums match the uncached formula
// exactly, so ties resolve the same way.
template <Metric M>
class InsertionTour {
 public:
  InsertionTour(const M& metric, std::size_t first, std::size_t second, std::size_t capacity)
      : metric_(metric) {
    order_.reserve(capacity);
    edgeLength_.reserve(capacity);
    const double length = metric_(first, second);
    order_ = {first, second};
    edgeLength_ = {length, length};
  }
  InsertionTour(const M&&, std::size_t, std::size_t, std::size_t) = delete;

  // Ties go to the first edge.
  void insertCheapest(std::size_t vertex) {
    const std::size_t m = order_.size();
    const double toFirst = metric_(order_[0], vertex);
    double fromDistance = toFirst;
    std::size_t bestEdge = 0;
    double bestIncrease = kInfinity;
    double bestFrom = 0.0;
    double bestTo = 0.0;
    for (std::size_t i = 0; i < m; ++i) {
      const double toDistance = i + 1 == m ? toFirst : metric_(order_[i + 1], vertex);
      const double increase = fromDistance + toDistance - edgeLength_[i];
      if (increase < bestIncrease) {
        bestIncrease = increase;
        bestEdge = i;
        bestFrom = fromDistance;
        bestTo = toDistance;
      }
      fromDistance = toDistance;
    }
    const auto position = static_cast<std::ptrdiff_t>(bestEdge + 1);
    order_.insert(order_.begin() + position, vertex);
    edgeLength_[bestEdge] = bestFrom;
    edgeLength_.insert(edgeLength_.begin() + position, bestTo);
  }

  [[nodiscard]] std::vector<std::size_t> release() && { return std::move(order_); }

 private:
  const M& metric_;
  std::vector<std::size_t> order_;
  std::vector<double> edgeLength_;  // edgeLength_[i] = d(order_[i], order_[i + 1 mod m])
};

}  // namespace detail

template <Metric M>
[[nodiscard]] Tour nearestNeighborTour(const M& metric) {
  const std::size_t n = metric.size();
  if (n == 0) {
    return Tour{};
  }
  std::vector<std::size_t> order;
  order.reserve(n);
  order.push_back(0);
  std::vector<std::size_t> unvisited(n - 1);
  std::iota(unvisited.begin(), unvisited.end(), std::size_t{1});

  std::size_t current = 0;
  while (!unvisited.empty()) {
    std::size_t bestSlot = 0;
    double bestDistance = kInfinity;
    for (std::size_t slot = 0; slot < unvisited.size(); ++slot) {
      const double distance = metric(current, unvisited[slot]);
      if (distance < bestDistance) {
        bestDistance = distance;
        bestSlot = slot;
      }
    }
    current = unvisited[bestSlot];
    order.push_back(current);
    unvisited[bestSlot] = unvisited.back();
    unvisited.pop_back();
  }
  return Tour::fromOrder(std::move(order), metric);
}

// Inserts vertices in index order, each at its cheapest position ("arbitrary insertion").
template <Metric M>
[[nodiscard]] Tour cheapestInsertionTour(const M& metric) {
  const std::size_t n = metric.size();
  if (n < 2) {
    return Tour::fromOrder(detail::identityOrder(n), metric);
  }
  detail::InsertionTour<M> tour(metric, 0, 1, n);
  for (std::size_t vertex = 2; vertex < n; ++vertex) {
    tour.insertCheapest(vertex);
  }
  return Tour::fromOrder(std::move(tour).release(), metric);
}

// Inserting the farthest vertex first builds the outline early, which usually beats index order.
template <Metric M>
[[nodiscard]] Tour farthestInsertionTour(const M& metric) {
  const std::size_t n = metric.size();
  if (n <= 3) {
    return Tour::fromOrder(detail::identityOrder(n), metric);
  }

  // -1 marks vertices already in the tour.
  std::vector<double> distanceToTour(n);
  for (std::size_t vertex = 0; vertex < n; ++vertex) {
    distanceToTour[vertex] = metric(0, vertex);
  }
  distanceToTour[0] = -1.0;
  const auto farthestOutside = [&distanceToTour] {
    return static_cast<std::size_t>(std::max_element(distanceToTour.begin(), distanceToTour.end()) -
                                    distanceToTour.begin());
  };
  const auto absorb = [&](std::size_t added) {
    distanceToTour[added] = -1.0;
    for (std::size_t vertex = 1; vertex < n; ++vertex) {
      if (distanceToTour[vertex] >= 0.0) {
        distanceToTour[vertex] = std::min(distanceToTour[vertex], metric(added, vertex));
      }
    }
  };

  const std::size_t second = farthestOutside();
  absorb(second);
  detail::InsertionTour<M> tour(metric, 0, second, n);
  for (std::size_t inserted = 2; inserted < n; ++inserted) {
    const std::size_t farthest = farthestOutside();
    tour.insertCheapest(farthest);
    absorb(farthest);
  }
  return Tour::fromOrder(std::move(tour).release(), metric);
}

// Implementations compute distances on the fly so they scale past what a matrix can hold.
class TourConstructor {
 public:
  TourConstructor() = default;
  TourConstructor(const TourConstructor&) = delete;
  TourConstructor& operator=(const TourConstructor&) = delete;
  TourConstructor(TourConstructor&&) = delete;
  TourConstructor& operator=(TourConstructor&&) = delete;
  virtual ~TourConstructor() = default;

  [[nodiscard]] virtual Tour construct(const Instance& instance) const = 0;
  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

class NearestNeighbor final : public TourConstructor {
 public:
  [[nodiscard]] Tour construct(const Instance& instance) const override {
    return nearestNeighborTour(EuclideanMetric(instance.points()));
  }
  [[nodiscard]] std::string_view name() const noexcept override { return "nn"; }
};

class CheapestInsertion final : public TourConstructor {
 public:
  [[nodiscard]] Tour construct(const Instance& instance) const override {
    return cheapestInsertionTour(EuclideanMetric(instance.points()));
  }
  [[nodiscard]] std::string_view name() const noexcept override { return "insertion"; }
};

class FarthestInsertion final : public TourConstructor {
 public:
  [[nodiscard]] Tour construct(const Instance& instance) const override {
    return farthestInsertionTour(EuclideanMetric(instance.points()));
  }
  [[nodiscard]] std::string_view name() const noexcept override { return "farthest"; }
};

}  // namespace tsp
