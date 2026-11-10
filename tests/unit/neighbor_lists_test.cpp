#include "tsp/neighbor_lists.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>

#include "tsp/generator.hpp"

namespace tsp {
namespace {

/// Reference k-nearest lists by full sort, with ties broken by vertex id.
std::vector<std::vector<std::uint32_t>> bruteForce(std::span<const Point> points, std::size_t k) {
  std::vector<std::vector<std::uint32_t>> lists(points.size());
  for (std::size_t v = 0; v < points.size(); ++v) {
    std::vector<std::uint32_t> others;
    for (std::size_t u = 0; u < points.size(); ++u) {
      if (u != v) {
        others.push_back(static_cast<std::uint32_t>(u));
      }
    }
    std::sort(others.begin(), others.end(), [&](std::uint32_t a, std::uint32_t b) {
      const double da = squaredDistance(points[v], points[a]);
      const double db = squaredDistance(points[v], points[b]);
      return da != db ? da < db : a < b;
    });
    others.resize(std::min(k, others.size()));
    lists[v] = others;
  }
  return lists;
}

void expectMatchesBruteForce(std::span<const Point> points, std::size_t k) {
  const NeighborLists lists(points, k);
  const auto expected = bruteForce(points, k);
  ASSERT_EQ(lists.size(), points.size());
  for (std::size_t v = 0; v < points.size(); ++v) {
    const auto actual = lists.of(v);
    ASSERT_EQ(actual.size(), expected[v].size()) << "vertex " << v;
    EXPECT_TRUE(std::equal(actual.begin(), actual.end(), expected[v].begin())) << "vertex " << v;
  }
}

TEST(NeighborLists, EmptyAndSingleton) {
  EXPECT_EQ(NeighborLists(std::span<const Point>(), 5).k(), 0U);
  const std::vector<Point> one{{1, 2}};
  const NeighborLists single(one, 5);
  EXPECT_EQ(single.k(), 0U);
  EXPECT_TRUE(single.of(0).empty());
}

TEST(NeighborLists, KIsCappedAtNMinusOne) {
  const std::vector<Point> points{{0, 0}, {1, 0}, {5, 0}};
  const NeighborLists lists(points, 10);
  EXPECT_EQ(lists.k(), 2U);
  EXPECT_EQ(lists.of(0)[0], 1U);
  EXPECT_EQ(lists.of(0)[1], 2U);
}

TEST(NeighborLists, MatchesBruteForceOnUniformPoints) {
  const Instance instance = generateUniformInstance(700, 100000, 9);
  expectMatchesBruteForce(instance.points(), 10);
}

TEST(NeighborLists, MatchesBruteForceWithManyDuplicates) {
  const Instance instance = generateUniformInstance(400, 3, 21);  // Only 49 distinct locations.
  expectMatchesBruteForce(instance.points(), 8);
}

TEST(NeighborLists, MatchesBruteForceOnCollinearPoints) {
  std::vector<Point> points;
  for (std::int32_t i = 0; i < 300; ++i) {
    points.push_back({(i * 7919) % 1000, 42});
  }
  expectMatchesBruteForce(points, 6);
}

TEST(NeighborLists, MatchesBruteForceOnClusteredExtremes) {
  constexpr std::int32_t kMax = std::numeric_limits<std::int32_t>::max();
  constexpr std::int32_t kMin = std::numeric_limits<std::int32_t>::min();
  std::vector<Point> points;
  for (std::int32_t i = 0; i < 60; ++i) {
    points.push_back({kMin + i, kMin + 2 * i});
    points.push_back({kMax - 3 * i, kMax - i});
    points.push_back({i * 1000, -i * 500});
  }
  expectMatchesBruteForce(points, 7);
}

TEST(NeighborLists, MatchesBruteForceWithOutliers) {
  // A dense cluster plus far outliers: the case an equal-width grid handles badly.
  std::vector<Point> points;
  const Instance cluster = generateUniformInstance(500, 500, 31);
  points.assign(cluster.points().begin(), cluster.points().end());
  points.push_back(
      {std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max()});
  points.push_back({-2'000'000'000, 7});
  points.push_back({3, 1'500'000'000});
  expectMatchesBruteForce(points, 10);
}

TEST(NeighborLists, MatchesBruteForceOnAxisAlignedLattice) {
  // Many points share each x and each y value, so quantile boundaries repeat.
  std::vector<Point> points;
  for (std::int32_t x = 0; x < 20; ++x) {
    for (std::int32_t y = 0; y < 15; ++y) {
      points.push_back({x * x, 3 * y});
    }
  }
  expectMatchesBruteForce(points, 9);
}

}  // namespace
}  // namespace tsp
