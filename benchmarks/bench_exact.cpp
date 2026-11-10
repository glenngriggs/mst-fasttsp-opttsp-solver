#include <benchmark/benchmark.h>

#include <cstddef>

#include "tsp/branch_and_bound.hpp"
#include "tsp/distance_matrix.hpp"
#include "tsp/generator.hpp"
#include "tsp/held_karp.hpp"
#include "tsp/metric.hpp"
#include "tsp/pipeline.hpp"

namespace tsp::bench {
namespace {

Instance exactInstance(std::size_t n) {
  return generateUniformInstance(n, 10'000, 31 * n + 7);
}

/// Search time only: the seed tour and distance matrix are prepared outside the timed loop.
void BM_BranchAndBound(benchmark::State& state) {
  const Instance instance = exactInstance(static_cast<std::size_t>(state.range(0)));
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  const Tour seed = makeDefaultPipeline()->solve(instance, {}).tour;
  for (auto _ : state) {
    BranchAndBound search(distances);
    Tour tour = search.solve(seed);
    benchmark::DoNotOptimize(tour);
  }
  BranchAndBound search(distances);
  (void)search.solve(seed);
  const SearchStats& stats = search.stats();
  state.counters["expanded"] = static_cast<double>(stats.nodesExpanded);
  state.counters["pruned"] = static_cast<double>(stats.nodesPruned);
}

void BM_HeldKarp(benchmark::State& state) {
  const Instance instance = exactInstance(static_cast<std::size_t>(state.range(0)));
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  for (auto _ : state) {
    HeldKarp dp(distances);
    Tour tour = dp.solve();
    benchmark::DoNotOptimize(tour);
  }
  HeldKarp dp(distances);
  (void)dp.solve();
  state.counters["states"] = static_cast<double>(dp.stats().nodesExpanded);
}

BENCHMARK(BM_BranchAndBound)->DenseRange(10, 16, 2)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_HeldKarp)->DenseRange(10, 16, 2)->Unit(benchmark::kMillisecond);

}  // namespace
}  // namespace tsp::bench
