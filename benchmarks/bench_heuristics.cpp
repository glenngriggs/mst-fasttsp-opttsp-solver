#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "bench_common.hpp"
#include "tsp/neighbor_lists.hpp"
#include "tsp/pipeline.hpp"
#include "tsp/solver_factory.hpp"

namespace tsp::bench {
namespace {

/// Runs a registered algorithm to completion (no deadline). Counters: tour cost and how far it is
/// above the MST weight, a lower bound on the optimal tour. The algorithms are deterministic, so
/// the counters come from one extra untimed run.
void BM_TourHeuristic(benchmark::State& state, const char* spec) {
  const BenchInstance& data = benchInstance(static_cast<std::size_t>(state.range(0)));
  const std::unique_ptr<Solver> solver = SolverFactory::withBuiltins().create(spec);
  for (auto _ : state) {
    SolveResult result = solver->solve(data.instance, {});
    benchmark::DoNotOptimize(result);
  }
  const double cost = solver->solve(data.instance, {}).tour.cost();
  state.counters["cost"] = cost;
  state.counters["over_mst_pct"] = (cost / data.mstWeight - 1.0) * 100.0;
}

#define TSP_TOUR_BENCHMARK(label, spec)            \
  BENCHMARK_CAPTURE(BM_TourHeuristic, label, spec) \
      ->Arg(1000)                                  \
      ->Arg(5000)                                  \
      ->Arg(10000)                                 \
      ->Unit(benchmark::kMillisecond)

TSP_TOUR_BENCHMARK(nn, "nn");
TSP_TOUR_BENCHMARK(insertion, "insertion");
TSP_TOUR_BENCHMARK(farthest, "farthest");
TSP_TOUR_BENCHMARK(insertion_2opt, "insertion+2opt");
TSP_TOUR_BENCHMARK(insertion_2opt_oropt, "insertion+2opt+oropt");
TSP_TOUR_BENCHMARK(nn_2opt_oropt, "nn+2opt+oropt");
TSP_TOUR_BENCHMARK(farthest_2opt_oropt, "farthest+2opt+oropt");

/// k-nearest-neighbour lists on the uniform instance and on a skewed one: the same points
/// squeezed into a small square plus a single far outlier at the int32 corner. The outlier
/// stretches the bounding box, so equal-width cells would put almost every point in one cell;
/// quantile cells keep both cases near the same speed.
void BM_NeighborLists(benchmark::State& state, bool withOutlier) {
  const std::size_t n = static_cast<std::size_t>(state.range(0));
  std::vector<Point> points;
  if (withOutlier) {
    const Instance cluster = generateUniformInstance(n - 1, 500, 20240607 + n);
    points.assign(cluster.points().begin(), cluster.points().end());
    points.push_back(
        {std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max()});
  } else {
    const Instance& uniform = benchInstance(n).instance;
    points.assign(uniform.points().begin(), uniform.points().end());
  }
  for (auto _ : state) {
    NeighborLists lists(points, HeuristicPipeline::kNeighborCount);
    benchmark::DoNotOptimize(lists);
  }
}
BENCHMARK_CAPTURE(BM_NeighborLists, uniform, false)->Arg(10000)->Unit(benchmark::kMillisecond);
BENCHMARK_CAPTURE(BM_NeighborLists, cluster_plus_outlier, true)
    ->Arg(10000)
    ->Unit(benchmark::kMillisecond);

}  // namespace
}  // namespace tsp::bench
