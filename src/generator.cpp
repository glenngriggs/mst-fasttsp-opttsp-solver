#include "tsp/generator.hpp"

#include <random>
#include <utility>
#include <vector>

namespace tsp {

Instance generateUniformInstance(std::size_t n, std::int32_t halfWidth, std::uint64_t seed) {
  std::mt19937_64 engine(seed);
  std::uniform_int_distribution<std::int32_t> coordinate(-halfWidth, halfWidth);
  std::vector<Point> points;
  points.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    const std::int32_t x = coordinate(engine);
    const std::int32_t y = coordinate(engine);
    points.push_back({x, y});
  }
  return Instance(std::move(points));
}

}  // namespace tsp
