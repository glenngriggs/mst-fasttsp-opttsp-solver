#include <benchmark/benchmark.h>

#include <cstddef>
#include <cstdlib>
#include <vector>

#include "bench_common.hpp"
#include "tsp/metric.hpp"
#include "tsp/mst.hpp"

namespace tsp::bench {
namespace {

template <typename Algorithm, typename MetricType>
void runMst(benchmark::State& state) {
  const BenchInstance& data = benchInstance(static_cast<std::size_t>(state.range(0)));
  const MetricType metric(data.instance.points());
  Algorithm algorithm;
  for (auto _ : state) {
    MstResult mst = algorithm.compute(metric);
    benchmark::DoNotOptimize(mst);
  }
  state.counters["weight"] = algorithm.compute(metric).weight;
}

void BM_PrimEuclidean(benchmark::State& state) {
  runMst<PrimMst, EuclideanMetric>(state);
}
void BM_KruskalEuclidean(benchmark::State& state) {
  runMst<KruskalMst, EuclideanMetric>(state);
}

/// Zone-restricted Prim needs border vertices to connect wild and safe, so this variant uses an
/// instance where every 20th vertex is moved onto a negative half-axis.
void BM_PrimZones(benchmark::State& state) {
  const auto n = static_cast<std::size_t>(state.range(0));
  std::vector<Point> points(benchInstance(n).instance.points().begin(),
                            benchInstance(n).instance.points().end());
  for (std::size_t i = 0; i < points.size(); i += 20) {
    if (i % 40 == 0) {
      points[i].y = 0;
      points[i].x = -std::abs(points[i].x);
    } else {
      points[i].x = 0;
      points[i].y = -std::abs(points[i].y);
    }
  }
  const ZoneRestrictedMetric metric(points);
  PrimMst prim;
  for (auto _ : state) {
    MstResult mst = prim.compute(metric);
    benchmark::DoNotOptimize(mst);
  }
  state.counters["weight"] = prim.compute(metric).weight;
}

BENCHMARK(BM_PrimEuclidean)->Arg(1000)->Arg(5000)->Arg(10000)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_KruskalEuclidean)->Arg(1000)->Arg(5000)->Arg(10000)->Unit(benchmark::kMillisecond);
BENCHMARK(BM_PrimZones)->Arg(1000)->Arg(5000)->Arg(10000)->Unit(benchmark::kMillisecond);

}  // namespace
}  // namespace tsp::bench
