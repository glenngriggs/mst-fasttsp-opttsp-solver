#include "tsp/improvers.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

#include "tsp/constructors.hpp"
#include "tsp/generator.hpp"
#include "tsp/metric.hpp"
#include "tsp/neighbor_lists.hpp"

namespace tsp {
namespace {

Tour randomTour(std::size_t n, std::uint64_t seed, const EuclideanMetric& metric) {
  std::vector<std::size_t> order = detail::identityOrder(n);
  std::mt19937_64 engine(seed);
  std::shuffle(order.begin() + 1, order.end(), engine);
  return Tour::fromOrder(std::move(order), metric);
}

/// True if no move in TwoOpt's neighbourhood shortens the tour: for every vertex a and each tour
/// neighbour b of a, no candidate c with d(a, c) < d(a, b) gives an improving exchange.
bool isTwoOptLocalOptimum(const Tour& tour, const EuclideanMetric& metric,
                          const NeighborLists& neighbors) {
  const std::size_t n = tour.size();
  std::vector<std::size_t> position(n);
  for (std::size_t i = 0; i < n; ++i) {
    position[tour.order()[i]] = i;
  }
  const auto next = [&](std::size_t v) { return tour.order()[(position[v] + 1) % n]; };
  const auto prev = [&](std::size_t v) { return tour.order()[(position[v] + n - 1) % n]; };
  for (std::size_t a = 0; a < n; ++a) {
    for (const bool forward : {true, false}) {
      const std::size_t b = forward ? next(a) : prev(a);
      for (const std::size_t c : neighbors.of(a)) {
        const std::size_t d = forward ? next(c) : prev(c);
        if (metric(a, c) >= metric(a, b) || c == b || d == a) {
          continue;
        }
        const double delta = metric(a, c) + metric(b, d) - metric(a, b) - metric(c, d);
        if (delta < -1e-7) {
          return false;
        }
      }
    }
  }
  return true;
}

/// Runs `improver` until it reports no change; returns the number of runs that changed the tour.
int runToConvergence(const TourImprover& improver, Tour& tour, const ImproveContext& context) {
  constexpr int kMaxRuns = 50;
  int changingRuns = 0;
  while (changingRuns < kMaxRuns && improver.improve(tour, context)) {
    ++changingRuns;
  }
  return changingRuns;
}

class ImproverTest : public ::testing::TestWithParam<std::uint64_t> {};

TEST_P(ImproverTest, TwoOptNeverIncreasesCostAndKeepsTourValid) {
  const Instance instance = generateUniformInstance(300, 100000, GetParam());
  const EuclideanMetric metric(instance.points());
  const NeighborLists neighbors(instance.points(), 10);
  const ImproveContext context{instance.points(), neighbors};

  Tour tour = randomTour(instance.size(), GetParam(), metric);
  const double before = tour.cost();
  EXPECT_TRUE(TwoOpt().improve(tour, context));
  ASSERT_TRUE(tour.isValid(instance.size()));
  EXPECT_LT(tour.cost(), before);
  EXPECT_NEAR(tour.cost(), closedTourLength(std::span<const std::size_t>(tour.order()), metric),
              1e-6);
}

TEST_P(ImproverTest, OrOptNeverIncreasesCostAndKeepsTourValid) {
  const Instance instance = generateUniformInstance(300, 100000, GetParam());
  const EuclideanMetric metric(instance.points());
  const NeighborLists neighbors(instance.points(), 10);
  const ImproveContext context{instance.points(), neighbors};

  Tour tour = cheapestInsertionTour(metric);
  const double before = tour.cost();
  OrOpt().improve(tour, context);
  ASSERT_TRUE(tour.isValid(instance.size()));
  EXPECT_LE(tour.cost(), before);
  EXPECT_NEAR(tour.cost(), closedTourLength(std::span<const std::size_t>(tour.order()), metric),
              1e-6);
}

TEST_P(ImproverTest, OrOptImprovesRandomTour) {
  const Instance instance = generateUniformInstance(200, 100000, GetParam());
  const EuclideanMetric metric(instance.points());
  const NeighborLists neighbors(instance.points(), 10);
  Tour tour = randomTour(instance.size(), GetParam() + 100, metric);
  const double before = tour.cost();
  EXPECT_TRUE(OrOpt().improve(tour, {instance.points(), neighbors}));
  ASSERT_TRUE(tour.isValid(instance.size()));
  EXPECT_LT(tour.cost(), before);
}

TEST_P(ImproverTest, RepeatedRunsConvergeToLocalOptimum) {
  // Don't-look bits make one run approximate; rerunning with every vertex queued converges.
  const Instance instance = generateUniformInstance(250, 100000, GetParam());
  const EuclideanMetric metric(instance.points());
  const NeighborLists neighbors(instance.points(), 10);
  const ImproveContext context{instance.points(), neighbors};
  Tour tour = randomTour(instance.size(), GetParam(), metric);

  EXPECT_LT(runToConvergence(TwoOpt(), tour, context), 50);
  EXPECT_TRUE(isTwoOptLocalOptimum(tour, metric, neighbors));
  const Tour converged = tour;
  EXPECT_FALSE(TwoOpt().improve(tour, context));
  EXPECT_EQ(tour.order(), converged.order());

  EXPECT_LT(runToConvergence(OrOpt(), tour, context), 50);
  ASSERT_TRUE(tour.isValid(instance.size()));
  EXPECT_LE(tour.cost(), converged.cost());
}

INSTANTIATE_TEST_SUITE_P(Seeds, ImproverTest, ::testing::Range<std::uint64_t>(1, 9));

TEST(TwoOpt, UncrossesASquare) {
  const std::vector<Point> points{{0, 0}, {10, 10}, {10, 0}, {0, 10}};
  const EuclideanMetric metric(points);
  const NeighborLists neighbors(points, 3);
  Tour tour = Tour::fromOrder({0, 1, 2, 3}, metric);  // Crossing diagonals.
  EXPECT_TRUE(TwoOpt().improve(tour, {points, neighbors}));
  EXPECT_DOUBLE_EQ(tour.cost(), 40.0);
}

TEST(OrOpt, RelocatesMisplacedVertex) {
  // Vertex 4 sits between 1 and 2 in the order but belongs between 0 and 1.
  const std::vector<Point> points{{0, 0}, {10, 0}, {10, 10}, {0, 10}, {5, -1}};
  const EuclideanMetric metric(points);
  const NeighborLists neighbors(points, 4);
  Tour tour = Tour::fromOrder({0, 1, 4, 2, 3}, metric);
  EXPECT_TRUE(OrOpt().improve(tour, {points, neighbors}));
  EXPECT_EQ(tour.order(), (std::vector<std::size_t>{0, 4, 1, 2, 3}));
}

TEST(Improvers, LeaveTinyToursAlone) {
  for (std::size_t n = 0; n <= 4; ++n) {
    const Instance instance = generateUniformInstance(n, 10, n);
    const EuclideanMetric metric(instance.points());
    const NeighborLists neighbors(instance.points(), 10);
    Tour tour = cheapestInsertionTour(metric);
    const double before = tour.cost();
    TwoOpt().improve(tour, {instance.points(), neighbors});
    OrOpt().improve(tour, {instance.points(), neighbors});
    EXPECT_TRUE(tour.isValid(n));
    EXPECT_LE(tour.cost(), before + 1e-9);
  }
}

TEST(Improvers, StopImmediatelyWhenDeadlineHasPassed) {
  const Instance instance = generateUniformInstance(2000, 100000, 3);
  const EuclideanMetric metric(instance.points());
  const NeighborLists neighbors(instance.points(), 10);
  const ImproveContext expired{instance.points(), neighbors,
                               Deadline::after(std::chrono::milliseconds(0))};
  Tour tour = randomTour(instance.size(), 3, metric);
  const double before = tour.cost();
  // At most one poll interval of work happens before the deadline is noticed.
  TwoOpt().improve(tour, expired);
  ASSERT_TRUE(tour.isValid(instance.size()));
  EXPECT_LE(tour.cost(), before);
  EXPECT_GT(tour.cost(), 0.5 * before);
}

}  // namespace
}  // namespace tsp
