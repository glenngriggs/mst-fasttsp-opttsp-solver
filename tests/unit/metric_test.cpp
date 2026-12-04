#include "tsp/metric.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <vector>

namespace tsp {
namespace {

const std::vector<Point> kPoints{{0, 0}, {3, 4}, {-3, -4}, {-6, 0}, {5, 5}};

TEST(EuclideanMetric, MatchesPointDistance) {
  const EuclideanMetric metric(kPoints);
  EXPECT_EQ(metric.size(), kPoints.size());
  EXPECT_DOUBLE_EQ(metric(0, 1), 5.0);
  EXPECT_DOUBLE_EQ(metric(1, 0), 5.0);
  EXPECT_DOUBLE_EQ(metric(2, 2), 0.0);
  EXPECT_DOUBLE_EQ(metric(1, 2), 10.0);
}

TEST(ZoneRestrictedMetric, ForbidsWildToSafeOnly) {
  const ZoneRestrictedMetric metric(kPoints);
  EXPECT_EQ(metric(1, 2), kInfinity);                              // safe - wild
  EXPECT_EQ(metric(2, 4), kInfinity);                              // wild - safe
  EXPECT_DOUBLE_EQ(metric(0, 2), 5.0);                             // border - wild
  EXPECT_DOUBLE_EQ(metric(0, 1), 5.0);                             // border - safe
  EXPECT_DOUBLE_EQ(metric(1, 4), EuclideanMetric(kPoints)(1, 4));  // safe - safe
  EXPECT_DOUBLE_EQ(metric(0, 3), 6.0);                             // border - border
}

TEST(SubsetMetric, RenumbersVertices) {
  const EuclideanMetric base(kPoints);
  const std::array<std::size_t, 3> ids{4, 0, 2};
  const SubsetMetric<EuclideanMetric> subset(base, ids);
  EXPECT_EQ(subset.size(), 3U);
  EXPECT_DOUBLE_EQ(subset(1, 2), base(0, 2));
  EXPECT_DOUBLE_EQ(subset(0, 1), base(4, 0));
}

TEST(MetricConcept, AcceptsCallablesWithSizeAndRejectsOthers) {
  struct Constant {
    [[nodiscard]] std::size_t size() const { return 3; }
    [[nodiscard]] double operator()(std::size_t /*i*/, std::size_t /*j*/) const { return 1.0; }
  };
  struct NoSize {
    [[nodiscard]] double operator()(std::size_t /*i*/, std::size_t /*j*/) const { return 1.0; }
  };
  static_assert(Metric<Constant>);
  static_assert(!Metric<NoSize>);
  static_assert(!Metric<int>);
}

}  // namespace
}  // namespace tsp
