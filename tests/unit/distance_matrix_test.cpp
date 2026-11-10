#include "tsp/distance_matrix.hpp"

#include <gtest/gtest.h>

#include <cstddef>

#include "tsp/generator.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

TEST(DistanceMatrix, DefaultIsEmpty) {
  const DistanceMatrix matrix;
  EXPECT_EQ(matrix.size(), 0U);
}

TEST(DistanceMatrix, MatchesMetricAndIsSymmetric) {
  const Instance instance = generateUniformInstance(40, 1000, 7);
  const EuclideanMetric metric(instance.points());
  const DistanceMatrix matrix = DistanceMatrix::build(metric);
  ASSERT_EQ(matrix.size(), instance.size());
  for (std::size_t i = 0; i < matrix.size(); ++i) {
    EXPECT_EQ(matrix(i, i), 0.0);
    for (std::size_t j = 0; j < matrix.size(); ++j) {
      EXPECT_EQ(matrix(i, j), metric(i, j));
      EXPECT_EQ(matrix(i, j), matrix(j, i));
    }
  }
}

TEST(DistanceMatrix, RowIsContiguousView) {
  const Instance instance = generateUniformInstance(10, 50, 3);
  const DistanceMatrix matrix = DistanceMatrix::build(EuclideanMetric(instance.points()));
  for (std::size_t i = 0; i < matrix.size(); ++i) {
    const auto row = matrix.row(i);
    ASSERT_EQ(row.size(), matrix.size());
    for (std::size_t j = 0; j < row.size(); ++j) {
      EXPECT_EQ(row[j], matrix(i, j));
    }
  }
  EXPECT_EQ(matrix.row(1).data(), matrix.row(0).data() + matrix.size());
}

TEST(DistanceMatrix, PreservesForbiddenEdges) {
  const Instance instance(std::vector<Point>{{1, 1}, {-1, -1}, {0, 0}});
  const DistanceMatrix matrix = DistanceMatrix::build(ZoneRestrictedMetric(instance.points()));
  EXPECT_EQ(matrix(0, 1), kInfinity);
  EXPECT_EQ(matrix(1, 0), kInfinity);
  EXPECT_LT(matrix(0, 2), kInfinity);
}

}  // namespace
}  // namespace tsp
