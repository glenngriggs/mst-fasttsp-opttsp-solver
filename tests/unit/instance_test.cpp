#include "tsp/instance.hpp"

#include <gtest/gtest.h>

#include <sstream>
#include <string>

namespace tsp {
namespace {

Instance parseText(const std::string& text) {
  std::istringstream in(text);
  return Instance::parse(in);
}

std::string parseError(const std::string& text) {
  try {
    (void)parseText(text);
  } catch (const InputError& error) {
    return error.what();
  }
  return "";
}

TEST(Instance, ParsesPointsInOrder) {
  const Instance instance = parseText("3\n0 0\n-5 7\n2147483647 -2147483648\n");
  ASSERT_EQ(instance.size(), 3U);
  EXPECT_EQ(instance.points()[0], (Point{0, 0}));
  EXPECT_EQ(instance.points()[1], (Point{-5, 7}));
  EXPECT_EQ(instance.points()[2], (Point{2147483647, -2147483647 - 1}));
}

TEST(Instance, ToleratesIrregularWhitespace) {
  const Instance instance = parseText("  2 \n 1   1  \n\n\t-1 -1   ");
  ASSERT_EQ(instance.size(), 2U);
  EXPECT_EQ(instance.points()[1], (Point{-1, -1}));
}

TEST(Instance, IgnoresTrailingContent) {
  EXPECT_EQ(parseText("1\n4 4\n5 5\nextra").size(), 1U);
}

TEST(Instance, AcceptsZeroVertices) {
  EXPECT_EQ(parseText("0\n").size(), 0U);
}

TEST(Instance, RejectsMissingCount) {
  EXPECT_EQ(parseError(""), "expected a vertex count");
  EXPECT_EQ(parseError("abc"), "expected a vertex count");
}

TEST(Instance, RejectsNegativeCount) {
  EXPECT_EQ(parseError("-3\n"), "vertex count must be non-negative, got -3");
}

TEST(Instance, RejectsTruncatedInput) {
  EXPECT_EQ(parseError("3\n1 1\n2 2\n"), "expected 3 vertices but input ended after 2");
  EXPECT_EQ(parseError("2\n1 1\n2"), "expected 2 vertices but input ended after 1");
}

TEST(Instance, RejectsMalformedCoordinates) {
  EXPECT_EQ(parseError("2\n1 1\nx 2\n"), "malformed coordinates for vertex 1");
}

TEST(Instance, RejectsCoordinatesOutsideInt32) {
  EXPECT_EQ(parseError("1\n2147483648 0\n"),
            "coordinates of vertex 0 are outside the 32-bit integer range");
  EXPECT_EQ(parseError("1\n0 -2147483649\n"),
            "coordinates of vertex 0 are outside the 32-bit integer range");
}

TEST(Instance, HugeCountWithShortInputFailsCleanly) {
  EXPECT_EQ(parseError("1000000000000\n1 1\n"),
            "expected 1000000000000 vertices but input ended after 1");
}

}  // namespace
}  // namespace tsp
