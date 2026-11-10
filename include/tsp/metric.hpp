#pragma once

#include <concepts>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include "tsp/geometry.hpp"

namespace tsp {

/// A symmetric, non-negative edge-weight function over vertices [0, size()).
///
/// Algorithms are templates over this concept rather than virtual interfaces: the weight lookup
/// sits in the innermost loop of every algorithm, and a template lets the compiler inline it.
/// Forbidden edges are reported as +infinity.
template <typename M>
concept Metric = requires(const M& metric, std::size_t i, std::size_t j) {
  { metric.size() } -> std::convertible_to<std::size_t>;
  { metric(i, j) } -> std::convertible_to<double>;
};

inline constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// Straight-line distance computed on demand: O(1) memory, one sqrt per lookup.
/// Non-owning view; the points must outlive the metric.
class EuclideanMetric {
 public:
  explicit EuclideanMetric(std::span<const Point> points) noexcept : points_(points) {}

  [[nodiscard]] std::size_t size() const noexcept { return points_.size(); }
  [[nodiscard]] double operator()(std::size_t i, std::size_t j) const noexcept {
    return euclideanDistance(points_[i], points_[j]);
  }

 private:
  std::span<const Point> points_;
};

/// Euclidean distance where edges between the wild and safe zones are forbidden (+infinity).
/// Zones are classified once at construction. The points must outlive the metric.
class ZoneRestrictedMetric {
 public:
  explicit ZoneRestrictedMetric(std::span<const Point> points) : points_(points) {
    zones_.reserve(points.size());
    for (const Point& point : points) {
      zones_.push_back(classifyZone(point));
    }
  }

  [[nodiscard]] std::size_t size() const noexcept { return points_.size(); }
  [[nodiscard]] double operator()(std::size_t i, std::size_t j) const noexcept {
    return edgeAllowed(zones_[i], zones_[j]) ? euclideanDistance(points_[i], points_[j])
                                             : kInfinity;
  }

 private:
  std::span<const Point> points_;
  std::vector<Zone> zones_;
};

/// Restricts a metric to a subset of its vertices, renumbered 0..ids.size()-1. Lets the same MST
/// code compute a bound over just the unvisited vertices of a partial tour. Non-owning.
template <Metric Base>
class SubsetMetric {
 public:
  SubsetMetric(const Base& base, std::span<const std::size_t> ids) noexcept
      : base_(&base), ids_(ids) {}

  [[nodiscard]] std::size_t size() const noexcept { return ids_.size(); }
  [[nodiscard]] double operator()(std::size_t i, std::size_t j) const noexcept {
    return (*base_)(ids_[i], ids_[j]);
  }

 private:
  const Base* base_;
  std::span<const std::size_t> ids_;
};

static_assert(Metric<EuclideanMetric>);
static_assert(Metric<ZoneRestrictedMetric>);
static_assert(Metric<SubsetMetric<EuclideanMetric>>);

}  // namespace tsp
