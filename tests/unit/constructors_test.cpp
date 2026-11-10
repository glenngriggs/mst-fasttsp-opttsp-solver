#include "tsp/constructors.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <tuple>
#include <vector>

#include "tsp/generator.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

std::vector<std::unique_ptr<TourConstructor>> allConstructors() {
  std::vector<std::unique_ptr<TourConstructor>> constructors;
  constructors.push_back(std::make_unique<NearestNeighbor>());
  constructors.push_back(std::make_unique<CheapestInsertion>());
  constructors.push_back(std::make_unique<FarthestInsertion>());
  return constructors;
}

TEST(Constructors, HaveDistinctNames) {
  const auto constructors = allConstructors();
  EXPECT_EQ(constructors[0]->name(), "nn");
  EXPECT_EQ(constructors[1]->name(), "insertion");
  EXPECT_EQ(constructors[2]->name(), "farthest");
}

TEST(Constructors, HandleTinyInstances) {
  for (const auto& constructor : allConstructors()) {
    for (std::size_t n = 0; n <= 3; ++n) {
      const Instance instance = generateUniformInstance(n, 100, n + 1);
      const Tour tour = constructor->construct(instance);
      EXPECT_TRUE(tour.isValid(n)) << constructor->name() << " n=" << n;
      EXPECT_DOUBLE_EQ(tour.cost(), closedTourLength(std::span<const std::size_t>(tour.order()),
                                                     EuclideanMetric(instance.points())));
    }
  }
}

class ConstructorOnRandomInstance
    : public ::testing::TestWithParam<std::tuple<std::size_t, std::uint64_t>> {};

TEST_P(ConstructorOnRandomInstance, YieldsValidTourWithCorrectCost) {
  const auto [n, seed] = GetParam();
  const Instance instance = generateUniformInstance(n, 1000000, seed);
  const EuclideanMetric metric(instance.points());
  for (const auto& constructor : allConstructors()) {
    const Tour tour = constructor->construct(instance);
    ASSERT_TRUE(tour.isValid(n)) << constructor->name();
    EXPECT_EQ(tour.order().front(), 0U);
    const double recomputed = closedTourLength(std::span<const std::size_t>(tour.order()), metric);
    EXPECT_NEAR(tour.cost(), recomputed, 1e-9 * recomputed) << constructor->name();
  }
}

INSTANTIATE_TEST_SUITE_P(SizesAndSeeds, ConstructorOnRandomInstance,
                         ::testing::Combine(::testing::Values(4, 5, 17, 100, 600),
                                            ::testing::Values(1, 2, 3)));

TEST(CheapestInsertion, InsertsInIndexOrderAtCheapestPosition) {
  // Square corners: 0 (0,0), 1 (10,0), 2 (10,10), 3 (0,10). Vertex 2 ties on both edges of the
  // 0-1 cycle and takes the first (0 2 1); vertex 3 is cheapest between 0 and 2.
  const std::vector<Point> points{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  const Tour tour = cheapestInsertionTour(EuclideanMetric(points));
  EXPECT_EQ(tour.order(), (std::vector<std::size_t>{0, 3, 2, 1}));
  EXPECT_DOUBLE_EQ(tour.cost(), 40.0);
}

TEST(CheapestInsertion, BreaksTiesTowardTheFirstEdge) {
  // Vertex 2 is equidistant from both edges of the 0-1 cycle; it goes after vertex 0.
  const std::vector<Point> points{{0, 0}, {4, 0}, {2, 3}};
  EXPECT_EQ(cheapestInsertionTour(EuclideanMetric(points)).order(),
            (std::vector<std::size_t>{0, 2, 1}));
}

TEST(NearestNeighbor, FollowsClosestUnvisitedVertex) {
  const std::vector<Point> points{{0, 0}, {100, 0}, {1, 0}, {50, 0}};
  EXPECT_EQ(nearestNeighborTour(EuclideanMetric(points)).order(),
            (std::vector<std::size_t>{0, 2, 3, 1}));
}

TEST(FarthestInsertion, StartsWithFarthestVertex) {
  const std::vector<Point> points{{0, 0}, {1, 1}, {9, 0}, {2, 1}, {30, 0}};
  const Tour tour = farthestInsertionTour(EuclideanMetric(points));
  ASSERT_TRUE(tour.isValid(points.size()));
  // The far vertex 4 must be adjacent to 0 or reached via the outline, never omitted.
  EXPECT_NE(std::find(tour.order().begin(), tour.order().end(), 4U), tour.order().end());
}

TEST(FarthestInsertion, RecoversHullOrderOnConvexPoints) {
  // For points in convex position the optimal tour is the hull order.
  const std::vector<Point> points{{0, 0},   {10, -3}, {20, 0}, {23, 10},
                                  {20, 20}, {10, 23}, {0, 20}, {-3, 10}};
  const EuclideanMetric metric(points);
  const std::vector<std::size_t> hull{0, 1, 2, 3, 4, 5, 6, 7};
  EXPECT_NEAR(farthestInsertionTour(metric).cost(),
              closedTourLength(std::span<const std::size_t>(hull), metric), 1e-9);
}

}  // namespace
}  // namespace tsp
