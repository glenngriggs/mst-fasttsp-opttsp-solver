#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>

#include "tsp/generator.hpp"
#include "tsp/instance.hpp"
#include "tsp/metric.hpp"
#include "tsp/mst.hpp"

namespace tsp::bench {

/// Uniform instance in [-10^6, 10^6]^2 plus its MST weight (a lower bound on any tour), built
/// once per size and shared by every benchmark.
struct BenchInstance {
  Instance instance;
  double mstWeight = 0.0;
};

inline const BenchInstance& benchInstance(std::size_t n) {
  static std::map<std::size_t, BenchInstance> cache;
  auto it = cache.find(n);
  if (it == cache.end()) {
    Instance instance = generateUniformInstance(n, 1'000'000, 20240607 + n);
    const double mstWeight = PrimMst{}.weight(EuclideanMetric(instance.points()));
    it = cache.emplace(n, BenchInstance{std::move(instance), mstWeight}).first;
  }
  return it->second;
}

}  // namespace tsp::bench
