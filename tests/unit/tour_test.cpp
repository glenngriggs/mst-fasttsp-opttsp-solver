#include "tsp/tour.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "test_helpers.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

const std::vector<Point> kSquare{{0, 0}, {0, 2}, {2, 2}, {2, 0}};

TEST(ClosedTourLength, IncludesClosingEdge) {
  const EuclideanMetric metric(kSquare);
  const std::vector<std::size_t> order{0, 1, 2, 3};
  EXPECT_DOUBLE_EQ(closedTourLength(std::span<const std::size_t>(order), metric), 8.0);
}

TEST(ClosedTourLength, DegenerateSizes) {
  const EuclideanMetric metric(kSquare);
  EXPECT_EQ(closedTourLength(std::span<const std::size_t>(), metric), 0.0);
  const std::vector<std::size_t> one{2};
  EXPECT_EQ(closedTourLength(std::span<const std::size_t>(one), metric), 0.0);
  const std::vector<std::size_t> two{0, 2};
  EXPECT_DOUBLE_EQ(closedTourLength(std::span<const std::size_t>(two), metric), 2.0 * metric(0, 2));
}

TEST(Tour, FromOrderComputesCost) {
  const Tour tour = Tour::fromOrder({0, 2, 1, 3}, EuclideanMetric(kSquare));
  EXPECT_NEAR(tour.cost(), 4.0 + 4.0 * std::sqrt(2.0), 1e-12);
  EXPECT_EQ(tour.size(), 4U);
  EXPECT_FALSE(tour.empty());
}

TEST(Tour, RotatesVertexZeroToFront) {
  const Tour tour = Tour::fromOrder({2, 3, 0, 1}, EuclideanMetric(kSquare));
  EXPECT_EQ(tour.order(), (std::vector<std::size_t>{0, 1, 2, 3}));
  EXPECT_DOUBLE_EQ(tour.cost(), 8.0);
}

TEST(Tour, RecomputeCostReplacesCachedValue) {
  Tour tour = testing::unitTour({0, 1, 2, 3});
  EXPECT_DOUBLE_EQ(tour.cost(), 4.0);
  EXPECT_DOUBLE_EQ(tour.recomputeCost(EuclideanMetric(kSquare)), 8.0);
  EXPECT_DOUBLE_EQ(tour.cost(), 8.0);
}

TEST(Tour, ValidPermutations) {
  EXPECT_TRUE(Tour().isValid(0));
  EXPECT_TRUE(testing::unitTour({0}).isValid(1));
  EXPECT_TRUE(testing::unitTour({0, 3, 1, 2}).isValid(4));
  EXPECT_NO_THROW(testing::unitTour({0, 3, 1, 2}).validate(4));
}

TEST(Tour, RejectsWrongLength) {
  EXPECT_FALSE(testing::unitTour({0, 1, 2}).isValid(4));
  EXPECT_FALSE(Tour().isValid(1));
}

TEST(Tour, RejectsDuplicatesAndOutOfRange) {
  EXPECT_FALSE(testing::unitTour({0, 1, 1, 2}).isValid(4));
  EXPECT_FALSE(testing::unitTour({0, 1, 2, 7}).isValid(4));
}

TEST(Tour, RejectsMissingVertexZero) {
  // Without vertex 0 the order cannot be rotated to start there.
  EXPECT_FALSE(testing::unitTour({1, 2, 3}).isValid(3));
}

TEST(Tour, ValidateExplainsViolation) {
  try {
    testing::unitTour({0, 1, 1}).validate(3);
    FAIL() << "expected std::invalid_argument";
  } catch (const std::invalid_argument& error) {
    EXPECT_STREQ(error.what(), "invalid tour: tour visits a vertex twice");
  }
}

}  // namespace
}  // namespace tsp
