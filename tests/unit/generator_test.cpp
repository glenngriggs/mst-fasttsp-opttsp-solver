#include "tsp/generator.hpp"

#include <gtest/gtest.h>

#include <cstddef>

namespace tsp {
namespace {

TEST(GenerateUniformInstance, IsDeterministicPerSeed) {
  const Instance first = generateUniformInstance(100, 1000, 42);
  const Instance second = generateUniformInstance(100, 1000, 42);
  const Instance other = generateUniformInstance(100, 1000, 43);
  ASSERT_EQ(first.size(), 100U);
  bool differs = false;
  for (std::size_t i = 0; i < first.size(); ++i) {
    EXPECT_EQ(first.points()[i], second.points()[i]);
    differs = differs || !(first.points()[i] == other.points()[i]);
  }
  EXPECT_TRUE(differs);
}

TEST(GenerateUniformInstance, RespectsBounds) {
  const Instance instance = generateUniformInstance(1000, 5, 1);
  for (const Point& point : instance.points()) {
    EXPECT_GE(point.x, -5);
    EXPECT_LE(point.x, 5);
    EXPECT_GE(point.y, -5);
    EXPECT_LE(point.y, 5);
  }
}

TEST(GenerateUniformInstance, ZeroPoints) {
  EXPECT_EQ(generateUniformInstance(0, 10, 1).size(), 0U);
}

}  // namespace
}  // namespace tsp
