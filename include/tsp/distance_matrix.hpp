#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "tsp/metric.hpp"

namespace tsp {

/// Precomputed symmetric weights in one contiguous row-major buffer.
///
/// Worth it when the same pair is looked up many times (branch and bound, Held-Karp): a lookup is
/// a single multiply-add and load instead of a sqrt, and a row is one cache-friendly span. A flat
/// buffer avoids the per-row allocations and pointer chase of vector<vector<double>>.
/// Memory is n^2 doubles, so it is not used for the large-instance heuristics.
class DistanceMatrix {
 public:
  DistanceMatrix() = default;

  /// Evaluates the upper triangle of `metric` once and mirrors it.
  template <Metric M>
  [[nodiscard]] static DistanceMatrix build(const M& metric) {
    DistanceMatrix matrix(metric.size());
    const std::size_t n = matrix.n_;
    for (std::size_t i = 0; i < n; ++i) {
      for (std::size_t j = i + 1; j < n; ++j) {
        const double weight = metric(i, j);
        matrix.data_[i * n + j] = weight;
        matrix.data_[j * n + i] = weight;
      }
    }
    return matrix;
  }

  [[nodiscard]] std::size_t size() const noexcept { return n_; }
  [[nodiscard]] double operator()(std::size_t i, std::size_t j) const noexcept {
    return data_[i * n_ + j];
  }
  [[nodiscard]] std::span<const double> row(std::size_t i) const noexcept {
    return std::span<const double>(data_).subspan(i * n_, n_);
  }

 private:
  explicit DistanceMatrix(std::size_t n) : n_(n), data_(n * n, 0.0) {}

  std::size_t n_ = 0;
  std::vector<double> data_;
};

static_assert(Metric<DistanceMatrix>);

}  // namespace tsp
