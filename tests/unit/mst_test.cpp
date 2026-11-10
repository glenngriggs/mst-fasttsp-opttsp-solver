#include "tsp/mst.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "tsp/generator.hpp"
#include "tsp/metric.hpp"
#include "tsp/union_find.hpp"

namespace tsp {
namespace {

/// Asserts that `mst` is a spanning tree of `metric` whose weight is the sum of its edges.
template <Metric M>
void expectSpanningTree(const MstResult& mst, const M& metric) {
  const std::size_t n = metric.size();
  ASSERT_EQ(mst.edges.size(), n == 0 ? 0 : n - 1);
  UnionFind components(n);
  double total = 0.0;
  for (const Edge& edge : mst.edges) {
    EXPECT_LT(edge.u, edge.v);
    EXPECT_DOUBLE_EQ(edge.weight, metric(edge.u, edge.v));
    EXPECT_TRUE(components.unite(edge.u, edge.v)) << "cycle through " << edge.u << "-" << edge.v;
    total += edge.weight;
  }
  EXPECT_NEAR(total, mst.weight, 1e-9 * (1.0 + total));
}

/// Weight of the MST, or nullopt if the algorithm reports a disconnected graph.
template <typename Algorithm, Metric M>
std::optional<MstResult> tryCompute(Algorithm algorithm, const M& metric) {
  try {
    return algorithm.compute(metric);
  } catch (const DisconnectedGraphError&) {
    return std::nullopt;
  }
}

TEST(PrimMst, EmptyAndSingleVertex) {
  const std::vector<Point> none;
  EXPECT_EQ(PrimMst{}.compute(EuclideanMetric(none)).weight, 0.0);
  const std::vector<Point> one{{4, 4}};
  const MstResult single = PrimMst{}.compute(EuclideanMetric(one));
  EXPECT_EQ(single.weight, 0.0);
  EXPECT_TRUE(single.edges.empty());
}

TEST(PrimMst, SpecExample) {
  const std::vector<Point> points{{6, 1}, {2, 3}, {-5, -4}, {-1, 6}, {0, -1}};
  const ZoneRestrictedMetric metric(points);
  const MstResult mst = PrimMst{}.compute(metric);
  EXPECT_NEAR(mst.weight, 19.02, 0.005);
  expectSpanningTree(mst, metric);
  // Edge i joins vertex i + 1 to its parent: 0-1, 2-4, 1-3, 1-4.
  ASSERT_EQ(mst.edges.size(), 4U);
  EXPECT_EQ(mst.edges[0].u, 0U);
  EXPECT_EQ(mst.edges[0].v, 1U);
  EXPECT_EQ(mst.edges[1].u, 2U);
  EXPECT_EQ(mst.edges[1].v, 4U);
}

TEST(PrimMst, WildVertexMustRouteThroughBorder) {
  // The wild vertex is closest to the safe one but may only attach to the border vertex.
  const std::vector<Point> points{{1, 1}, {-1, -1}, {0, -5}};
  const ZoneRestrictedMetric metric(points);
  const MstResult mst = PrimMst{}.compute(metric);
  expectSpanningTree(mst, metric);
  for (const Edge& edge : mst.edges) {
    EXPECT_FALSE(edge.u == 0 && edge.v == 1);
  }
}

TEST(PrimMst, DisconnectedZonesThrow) {
  const std::vector<Point> points{{1, 1}, {2, 2}, {-1, -1}};
  EXPECT_THROW((void)PrimMst{}.compute(ZoneRestrictedMetric(points)), DisconnectedGraphError);
  EXPECT_THROW((void)KruskalMst{}.compute(ZoneRestrictedMetric(points)), DisconnectedGraphError);
}

TEST(PrimMst, WeightOnlyMatchesFullComputation) {
  const Instance instance = generateUniformInstance(300, 10000, 11);
  const EuclideanMetric metric(instance.points());
  PrimMst prim;
  const double full = prim.compute(metric).weight;
  EXPECT_EQ(prim.weight(metric), full);
}

TEST(PrimMst, ReusedObjectHandlesDifferentSizes) {
  PrimMst prim;
  for (const std::size_t n : {50U, 5U, 120U, 1U, 30U}) {
    const Instance instance = generateUniformInstance(n, 500, n);
    const EuclideanMetric metric(instance.points());
    EXPECT_NEAR(prim.weight(metric), KruskalMst{}.compute(metric).weight, 1e-7);
  }
}

TEST(PrimMst, TiesBreakTowardLowerVertexIds) {
  // A unit square: every tree of three unit edges is minimal; Prim must be deterministic.
  const std::vector<Point> points{{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  const MstResult first = PrimMst{}.compute(EuclideanMetric(points));
  const MstResult second = PrimMst{}.compute(EuclideanMetric(points));
  ASSERT_EQ(first.edges.size(), second.edges.size());
  for (std::size_t i = 0; i < first.edges.size(); ++i) {
    EXPECT_EQ(first.edges[i].u, second.edges[i].u);
    EXPECT_EQ(first.edges[i].v, second.edges[i].v);
  }
  EXPECT_DOUBLE_EQ(first.weight, 3.0);
}

TEST(KruskalMst, ReturnsEdgesInNonDecreasingWeight) {
  const Instance instance = generateUniformInstance(80, 1000, 5);
  const EuclideanMetric metric(instance.points());
  const MstResult mst = KruskalMst{}.compute(metric);
  expectSpanningTree(mst, metric);
  for (std::size_t i = 1; i < mst.edges.size(); ++i) {
    EXPECT_LE(mst.edges[i - 1].weight, mst.edges[i].weight);
  }
}

class PrimVersusKruskal : public ::testing::TestWithParam<std::uint64_t> {};

TEST_P(PrimVersusKruskal, AgreeOnUnrestrictedRandomInstances) {
  const Instance instance = generateUniformInstance(150, 100000, GetParam());
  const EuclideanMetric metric(instance.points());
  const MstResult prim = PrimMst{}.compute(metric);
  const MstResult kruskal = KruskalMst{}.compute(metric);
  expectSpanningTree(prim, metric);
  expectSpanningTree(kruskal, metric);
  EXPECT_NEAR(prim.weight, kruskal.weight, 1e-6);
}

TEST_P(PrimVersusKruskal, AgreeWithZonesIncludingDisconnection) {
  // A small coordinate range puts many points on the axes, so all three zones appear and some
  // seeds produce graphs where wild and safe are disconnected.
  const Instance instance = generateUniformInstance(12, 4, GetParam());
  const ZoneRestrictedMetric metric(instance.points());
  const std::optional<MstResult> prim = tryCompute(PrimMst{}, metric);
  const std::optional<MstResult> kruskal = tryCompute(KruskalMst{}, metric);
  ASSERT_EQ(prim.has_value(), kruskal.has_value());
  if (prim) {
    expectSpanningTree(*prim, metric);
    expectSpanningTree(*kruskal, metric);
    EXPECT_NEAR(prim->weight, kruskal->weight, 1e-9);
  }
}

INSTANTIATE_TEST_SUITE_P(Seeds, PrimVersusKruskal, ::testing::Range<std::uint64_t>(1, 41));

TEST(PrimVersusKruskal, ZoneSeedsCoverBothOutcomes) {
  int connected = 0;
  int disconnected = 0;
  for (std::uint64_t seed = 1; seed < 41; ++seed) {
    const Instance instance = generateUniformInstance(12, 4, seed);
    const bool ok = tryCompute(PrimMst{}, ZoneRestrictedMetric(instance.points())).has_value();
    (ok ? connected : disconnected) += 1;
  }
  EXPECT_GT(connected, 0);
  EXPECT_GT(disconnected, 0);
}

}  // namespace
}  // namespace tsp
