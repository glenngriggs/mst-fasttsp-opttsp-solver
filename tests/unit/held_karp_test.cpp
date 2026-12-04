#include "tsp/held_karp.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <vector>

#include "test_helpers.hpp"
#include "tsp/generator.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

TEST(HeldKarp, TinyInstances) {
  for (std::size_t n = 0; n <= 3; ++n) {
    const Instance instance = generateUniformInstance(n, 100, 9);
    const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
    HeldKarp dp(distances);
    const Tour tour = dp.solve();
    EXPECT_TRUE(tour.isValid(n));
    EXPECT_NEAR(tour.cost(), testing::bruteForceOptimum(distances), 1e-9);
  }
}

TEST(HeldKarp, SquareHasPerimeterTour) {
  const std::vector<Point> points{{0, 0}, {5, 5}, {5, 0}, {0, 5}};
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(points));
  HeldKarp dp(distances);
  const Tour tour = dp.solve();
  EXPECT_DOUBLE_EQ(tour.cost(), 20.0);
  EXPECT_TRUE(tour.isValid(4));
}

TEST(HeldKarp, CountsDpStates) {
  // Every (subset, end) pair with |subset| >= 2 over m = n - 1 vertices: m * 2^(m-1) - m.
  const Instance instance = generateUniformInstance(8, 1000, 4);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  HeldKarp dp(distances);
  (void)dp.solve();
  constexpr std::size_t kM = 7;
  EXPECT_EQ(dp.stats().nodesExpanded, kM * (std::size_t{1} << (kM - 1)) - kM);
  EXPECT_TRUE(dp.stats().provenOptimal);
}

TEST(HeldKarp, MatchesBruteForceOnElevenVertices) {
  const Instance instance = generateUniformInstance(11, 50, 77);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  HeldKarp dp(distances);
  EXPECT_NEAR(dp.solve().cost(), testing::bruteForceOptimum(distances), 1e-9);
}

TEST(HeldKarpSolver, RejectsLargeInstances) {
  const Instance instance = generateUniformInstance(HeldKarp::kMaxVertices + 1, 100, 1);
  EXPECT_THROW((void)HeldKarpSolver().solve(instance, {}), std::invalid_argument);
}

TEST(HeldKarpSolver, ReportsStatsAndName) {
  const Instance instance = generateUniformInstance(9, 1000, 12);
  const HeldKarpSolver solver;
  const SolveResult result = solver.solve(instance, {});
  EXPECT_TRUE(result.tour.isValid(9));
  ASSERT_TRUE(result.stats.search.has_value());
  EXPECT_GT(result.stats.search->nodesExpanded, 0U);
  EXPECT_EQ(solver.name(), "heldkarp");
}

}  // namespace
}  // namespace tsp
