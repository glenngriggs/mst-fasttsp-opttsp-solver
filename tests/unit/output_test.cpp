#include "tsp/output.hpp"

#include <gtest/gtest.h>

#include <iomanip>
#include <sstream>
#include <vector>

#include "tsp/geometry.hpp"
#include "tsp/metric.hpp"
#include "tsp/tour.hpp"

namespace tsp {
namespace {

TEST(FormatCost, TwoDecimalsWithRounding) {
  EXPECT_EQ(formatCost(0.0), "0.00");
  EXPECT_EQ(formatCost(402.069), "402.07");
  EXPECT_EQ(formatCost(19.0249), "19.02");
  EXPECT_EQ(formatCost(6074005737.956), "6074005737.96");
}

TEST(FormatCost, MatchesIostreamFixedFormatting) {
  for (const double value : {0.005, 0.015, 1.125, 2.675, 457.825, 8185998.285, 1e15 + 0.5}) {
    std::ostringstream expected;
    expected << std::fixed << std::setprecision(2) << value;
    EXPECT_EQ(formatCost(value), expected.str()) << value;
  }
}

TEST(FormatFixed, HonorsPrecision) {
  EXPECT_EQ(formatFixed(1.23456, 3), "1.235");
  EXPECT_EQ(formatFixed(7.0, 0), "7");
}

TEST(WriteMst, WeightThenEdges) {
  MstResult mst;
  mst.weight = 19.0249;
  mst.edges = {{0, 1, 4.47}, {2, 4, 5.83}};
  std::ostringstream out;
  writeMst(out, mst);
  EXPECT_EQ(out.str(), "19.02\n0 1\n2 4\n");
}

TEST(WriteTour, CostThenOrderWithTrailingSpace) {
  std::ostringstream out;
  const std::vector<Point> points{{6, 1}, {2, 3}, {-5, -4}, {-1, 6}, {0, -1}};
  writeTour(out, Tour::fromOrder({0, 4, 2, 3, 1}, EuclideanMetric(points)));
  EXPECT_EQ(out.str(), "31.64\n0 4 2 3 1 \n");
}

TEST(WriteTour, EmptyTour) {
  std::ostringstream out;
  writeTour(out, Tour());
  EXPECT_EQ(out.str(), "0.00\n\n");
}

TEST(Output, DoesNotChangeStreamFormatting) {
  std::ostringstream out;
  const std::vector<Point> pair{{0, 0}, {0, 1}};
  writeTour(out, Tour::fromOrder({0, 1}, EuclideanMetric(pair)));
  out << 0.5;
  EXPECT_EQ(out.str(), "2.00\n0 1 \n0.5");
}

}  // namespace
}  // namespace tsp
