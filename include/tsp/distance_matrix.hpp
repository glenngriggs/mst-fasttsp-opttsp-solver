#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "tsp/metric.hpp"

namespace tsp {

// Flat row-major n x n buffer. Only worth its n^2 memory when pairs are read many times, as in
// the exact solvers.
class DistanceMatrix {
 public:
  DistanceMatrix() = default;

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
