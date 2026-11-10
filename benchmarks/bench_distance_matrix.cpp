#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "tsp/distance_matrix.hpp"
#include "tsp/generator.hpp"
#include "tsp/metric.hpp"

namespace tsp::bench {
namespace {

/// The layout DistanceMatrix replaces: one heap allocation per row.
class NestedMatrix {
 public:
  explicit NestedMatrix(const EuclideanMetric& metric)
      : rows_(metric.size(), std::vector<double>(metric.size())) {
    for (std::size_t i = 0; i < metric.size(); ++i) {
      for (std::size_t j = 0; j < metric.size(); ++j) {
        rows_[i][j] = metric(i, j);
      }
    }
  }
  [[nodiscard]] std::size_t size() const noexcept { return rows_.size(); }
  [[nodiscard]] double operator()(std::size_t i, std::size_t j) const noexcept {
    return rows_[i][j];
  }

 private:
  std::vector<std::vector<double>> rows_;
};

std::vector<std::pair<std::size_t, std::size_t>> randomPairs(std::size_t n, std::size_t count) {
  std::mt19937_64 engine(99);
  std::uniform_int_distribution<std::size_t> pick(0, n - 1);
  std::vector<std::pair<std::size_t, std::size_t>> pairs(count);
  for (auto& pair : pairs) {
    pair = {pick(engine), pick(engine)};
  }
  return pairs;
}

/// Sums every entry row by row: the access pattern of building bounds and candidate lists.
template <typename Matrix>
void sweep(benchmark::State& state, const Matrix& matrix) {
  const std::size_t n = matrix.size();
  for (auto _ : state) {
    double total = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      for (std::size_t j = 0; j < n; ++j) {
        total += matrix(i, j);
      }
    }
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(n * n));
}

/// Scattered lookups: the access pattern of branch and bound over a permuted path.
template <typename Matrix>
void scattered(benchmark::State& state, const Matrix& matrix) {
  const auto pairs = randomPairs(matrix.size(), 1 << 20);
  for (auto _ : state) {
    double total = 0.0;
    for (const auto& [i, j] : pairs) {
      total += matrix(i, j);
    }
    benchmark::DoNotOptimize(total);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(pairs.size()));
}

Instance matrixInstance(benchmark::State& state) {
  return generateUniformInstance(static_cast<std::size_t>(state.range(0)), 1'000'000, 5);
}

void BM_SweepFlat(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  sweep(state, DistanceMatrix::build(EuclideanMetric(instance.points())));
}
void BM_SweepNested(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  sweep(state, NestedMatrix(EuclideanMetric(instance.points())));
}
void BM_SweepOnTheFly(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  sweep(state, EuclideanMetric(instance.points()));
}
void BM_ScatteredFlat(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  scattered(state, DistanceMatrix::build(EuclideanMetric(instance.points())));
}
void BM_ScatteredNested(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  scattered(state, NestedMatrix(EuclideanMetric(instance.points())));
}
void BM_ScatteredOnTheFly(benchmark::State& state) {
  const Instance instance = matrixInstance(state);
  scattered(state, EuclideanMetric(instance.points()));
}

BENCHMARK(BM_SweepFlat)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_SweepNested)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_SweepOnTheFly)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_ScatteredFlat)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_ScatteredNested)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_ScatteredOnTheFly)->Arg(1000)->Arg(4000)->Unit(benchmark::kMicrosecond);

}  // namespace
}  // namespace tsp::bench
