#include "tsp/geometry.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>

namespace tsp {
namespace {

constexpr std::int32_t kMin = std::numeric_limits<std::int32_t>::min();
constexpr std::int32_t kMax = std::numeric_limits<std::int32_t>::max();

TEST(ClassifyZone, OriginIsBorder) {
  EXPECT_EQ(classifyZone({0, 0}), Zone::kBorder);
}

TEST(ClassifyZone, NegativeHalfAxesAreBorder) {
  EXPECT_EQ(classifyZone({-1, 0}), Zone::kBorder);
  EXPECT_EQ(classifyZone({0, -1}), Zone::kBorder);
  EXPECT_EQ(classifyZone({kMin, 0}), Zone::kBorder);
  EXPECT_EQ(classifyZone({0, kMin}), Zone::kBorder);
}

TEST(ClassifyZone, PositiveHalfAxesAreSafe) {
  EXPECT_EQ(classifyZone({1, 0}), Zone::kSafe);
  EXPECT_EQ(classifyZone({0, 1}), Zone::kSafe);
  EXPECT_EQ(classifyZone({kMax, 0}), Zone::kSafe);
}

TEST(ClassifyZone, ThirdQuadrantIsWild) {
  EXPECT_EQ(classifyZone({-1, -1}), Zone::kWild);
  EXPECT_EQ(classifyZone({kMin, kMin}), Zone::kWild);
}

TEST(ClassifyZone, OtherQuadrantsAreSafe) {
  EXPECT_EQ(classifyZone({1, 1}), Zone::kSafe);
  EXPECT_EQ(classifyZone({-1, 1}), Zone::kSafe);
  EXPECT_EQ(classifyZone({1, -1}), Zone::kSafe);
  EXPECT_EQ(classifyZone({kMax, kMin}), Zone::kSafe);
}

TEST(ClassifyZone, IsUsableAtCompileTime) {
  static_assert(classifyZone({-3, -4}) == Zone::kWild);
  static_assert(classifyZone({0, 0}) == Zone::kBorder);
}

TEST(EdgeAllowed, SameZoneOrBorderEndpoint) {
  EXPECT_TRUE(edgeAllowed(Zone::kSafe, Zone::kSafe));
  EXPECT_TRUE(edgeAllowed(Zone::kWild, Zone::kWild));
  EXPECT_TRUE(edgeAllowed(Zone::kBorder, Zone::kBorder));
  EXPECT_TRUE(edgeAllowed(Zone::kWild, Zone::kBorder));
  EXPECT_TRUE(edgeAllowed(Zone::kBorder, Zone::kSafe));
  EXPECT_FALSE(edgeAllowed(Zone::kWild, Zone::kSafe));
  EXPECT_FALSE(edgeAllowed(Zone::kSafe, Zone::kWild));
}

TEST(Distance, ThreeFourFive) {
  EXPECT_DOUBLE_EQ(squaredDistance({0, 0}, {3, 4}), 25.0);
  EXPECT_DOUBLE_EQ(euclideanDistance({0, 0}, {3, 4}), 5.0);
  EXPECT_DOUBLE_EQ(euclideanDistance({-1, -1}, {2, 3}), 5.0);
}

TEST(Distance, IsSymmetricAndZeroOnSelf) {
  const Point a{12345, -678};
  const Point b{-999, 4321};
  EXPECT_EQ(euclideanDistance(a, b), euclideanDistance(b, a));
  EXPECT_EQ(euclideanDistance(a, a), 0.0);
}

TEST(Distance, Int32ExtremesDoNotOverflow) {
  // Each difference is 2^32 - 1, so the squared distance 2 * (2^32 - 1)^2 overflows int64.
  const Point low{kMin, kMin};
  const Point high{kMax, kMax};
  const double span = 4294967295.0;
  EXPECT_DOUBLE_EQ(squaredDistance(low, high), 2.0 * span * span);
  EXPECT_DOUBLE_EQ(euclideanDistance(low, high), std::sqrt(2.0) * span);
  EXPECT_DOUBLE_EQ(euclideanDistance({kMin, 0}, {kMax, 0}), span);
}

TEST(Distance, ExactForLargeValuesBelowTwoToThe53) {
  // 67108864^2 = 2^52, and 2^52 + 1 is still exactly representable.
  EXPECT_EQ(squaredDistance({0, 0}, {67108864, 1}), 4503599627370497.0);
}

}  // namespace
}  // namespace tsp
