#include "tsp/svg.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "tsp/constructors.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

std::size_t count(const std::string& text, const std::string& needle) {
  std::size_t occurrences = 0;
  for (std::size_t at = text.find(needle); at != std::string::npos;
       at = text.find(needle, at + needle.size())) {
    ++occurrences;
  }
  return occurrences;
}

const std::vector<Point> kPoints{{0, 0}, {10, 0}, {10, 10}, {-5, -5}, {-3, 4}};

TEST(Svg, MstDrawsOneLinePerEdgeAndOneCirclePerVertex) {
  const ZoneRestrictedMetric metric(kPoints);
  const MstResult mst = PrimMst{}.compute(metric);
  std::ostringstream out;
  writeMstSvg(out, kPoints, mst);
  const std::string svg = out.str();
  EXPECT_EQ(svg.rfind("<svg xmlns=\"http://www.w3.org/2000/svg\"", 0), 0U);
  EXPECT_NE(svg.find("</svg>"), std::string::npos);
  EXPECT_EQ(count(svg, "<line "), mst.edges.size());
  // One circle per vertex plus three legend markers.
  EXPECT_EQ(count(svg, "<circle "), kPoints.size() + 3);
  EXPECT_NE(svg.find("weight 32.07"), std::string::npos);
  EXPECT_NE(svg.find(">wild<"), std::string::npos);
}

TEST(Svg, TourDrawsClosedPolygonAndHighlightsStart) {
  const Tour tour = cheapestInsertionTour(EuclideanMetric(kPoints));
  std::ostringstream out;
  writeTourSvg(out, kPoints, tour);
  const std::string svg = out.str();
  EXPECT_EQ(count(svg, "<polygon "), 1U);
  EXPECT_EQ(count(svg, "<circle "), kPoints.size() + 1);
  EXPECT_NE(svg.find("Tour: 5 vertices"), std::string::npos);
}

TEST(Svg, StaysInsideViewBoxForExtremeCoordinates) {
  constexpr std::int32_t kMin = std::numeric_limits<std::int32_t>::min();
  constexpr std::int32_t kMax = std::numeric_limits<std::int32_t>::max();
  const std::vector<Point> points{{kMin, kMin}, {kMax, kMax}, {0, 0}};
  std::ostringstream out;
  writeTourSvg(out, points, Tour::fromOrder({0, 1, 2}, EuclideanMetric(points)));
  const std::string svg = out.str();
  EXPECT_EQ(svg.find("e+"), std::string::npos) << "coordinates must be plain decimals";
  for (const char* negative : {"\"-", " -", ",-"}) {
    EXPECT_EQ(svg.find(negative), std::string::npos) << "no negative coordinates after scaling";
  }
}

TEST(Svg, EmptyAndSinglePointInstances) {
  std::ostringstream empty;
  writeTourSvg(empty, {}, Tour());
  EXPECT_NE(empty.str().find("</svg>"), std::string::npos);
  const std::vector<Point> one{{7, 7}};
  std::ostringstream single;
  writeMstSvg(single, one, MstResult{});
  EXPECT_EQ(count(single.str(), "<circle "), 1U + 3U);
}

}  // namespace
}  // namespace tsp
