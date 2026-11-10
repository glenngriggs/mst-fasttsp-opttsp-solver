#include "tsp/branch_and_bound.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <vector>

#include "test_helpers.hpp"
#include "tsp/constructors.hpp"
#include "tsp/generator.hpp"
#include "tsp/held_karp.hpp"
#include "tsp/pipeline.hpp"

namespace tsp {
namespace {

class ExactSolversAgree : public ::testing::TestWithParam<std::tuple<std::size_t, std::uint64_t>> {
};

TEST_P(ExactSolversAgree, BranchAndBoundEqualsHeldKarpEqualsBruteForce) {
  const auto [n, seed] = GetParam();
  const Instance instance = generateUniformInstance(n, 1000, seed);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  const double optimum = testing::bruteForceOptimum(distances);

  BranchAndBound search(distances);
  const Tour bnb = search.solve(nearestNeighborTour(distances));
  ASSERT_TRUE(bnb.isValid(n));
  EXPECT_NEAR(bnb.cost(), optimum, 1e-9);
  EXPECT_NEAR(closedTourLength(std::span<const std::size_t>(bnb.order()), distances), bnb.cost(),
              1e-9);
  EXPECT_TRUE(search.stats().provenOptimal);
  ASSERT_TRUE(search.stats().rootLowerBound.has_value());
  EXPECT_LE(*search.stats().rootLowerBound, optimum + 1e-9);

  HeldKarp dp(distances);
  const Tour heldKarp = dp.solve();
  ASSERT_TRUE(heldKarp.isValid(n));
  EXPECT_NEAR(heldKarp.cost(), optimum, 1e-9);
}

INSTANTIATE_TEST_SUITE_P(SizesAndSeeds, ExactSolversAgree,
                         ::testing::Combine(::testing::Range<std::size_t>(4, 11),
                                            ::testing::Values(11, 22, 33)));

// The solvers keep a reference to the matrix, so a temporary must not bind to it.
static_assert(std::is_constructible_v<BranchAndBound, const DistanceMatrix&>);
static_assert(!std::is_constructible_v<BranchAndBound, DistanceMatrix>);
static_assert(!std::is_constructible_v<BranchAndBound, const DistanceMatrix&&>);
static_assert(!std::is_constructible_v<HeldKarp, DistanceMatrix>);

TEST(BranchAndBound, TinyInstancesAreTrivial) {
  for (std::size_t n = 0; n <= 3; ++n) {
    const Instance instance = generateUniformInstance(n, 100, 1);
    const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
    BranchAndBound search(distances);
    const Tour tour = search.solve(cheapestInsertionTour(distances));
    EXPECT_TRUE(tour.isValid(n));
    EXPECT_TRUE(search.stats().provenOptimal);
    EXPECT_EQ(search.stats().nodesExpanded, 0U);
  }
}

TEST(BranchAndBound, RejectsSeedForDifferentInstance) {
  const Instance instance = generateUniformInstance(6, 100, 1);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  BranchAndBound search(distances);
  EXPECT_THROW((void)search.solve(testing::unitTour({0, 1, 2})), std::invalid_argument);
}

TEST(BranchAndBound, BetterSeedPrunesMore) {
  const Instance instance = generateUniformInstance(13, 10000, 8);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  BranchAndBound fromIdentity(distances);
  const Tour weak = fromIdentity.solve(Tour::fromOrder(detail::identityOrder(13), distances));
  BranchAndBound fromOptimum(distances);
  const Tour strong = fromOptimum.solve(weak);
  EXPECT_NEAR(weak.cost(), strong.cost(), 1e-9);
  EXPECT_LT(fromOptimum.stats().nodesExpanded, fromIdentity.stats().nodesExpanded);
}

TEST(BranchAndBound, ExpiredDeadlineReturnsSeedUnproven) {
  const Instance instance = generateUniformInstance(40, 100000, 3);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  const Tour seed = nearestNeighborTour(distances);
  BranchAndBound search(distances);
  const Tour result = search.solve(seed, Deadline::after(std::chrono::milliseconds(0)));
  ASSERT_TRUE(result.isValid(instance.size()));
  EXPECT_LE(result.cost(), seed.cost());
  EXPECT_FALSE(search.stats().provenOptimal);
  EXPECT_EQ(search.stats().nodesExpanded, 0U);
  EXPECT_FALSE(search.stats().rootLowerBound.has_value());
}

TEST(BranchAndBound, StopsWithinOneNodeOfTheDeadline) {
  // 300 vertices: each node costs a 300-vertex Prim, so the search cannot finish in 20 ms, and
  // one node takes well under a millisecond. Allow a wide margin for loaded machines.
  const Instance instance = generateUniformInstance(300, 100000, 4);
  const DistanceMatrix distances = DistanceMatrix::build(EuclideanMetric(instance.points()));
  BranchAndBound search(distances);
  const Stopwatch stopwatch;
  const Tour result =
      search.solve(nearestNeighborTour(distances), Deadline::after(std::chrono::milliseconds(20)));
  EXPECT_LT(stopwatch.elapsed().count(), 2000.0);
  EXPECT_TRUE(result.isValid(instance.size()));
  EXPECT_FALSE(search.stats().provenOptimal);
}

TEST(BranchAndBoundSolver, SolvesTwentyFiveVertexInstance) {
  const Instance instance = generateUniformInstance(25, 1000, 2024);
  const BranchAndBoundSolver solver(makeDefaultPipeline());
  const SolveResult result = solver.solve(instance, {});
  ASSERT_TRUE(result.tour.isValid(instance.size()));
  ASSERT_TRUE(result.stats.search.has_value());
  EXPECT_TRUE(result.stats.search->provenOptimal);
  // The heuristic seed is an upper bound on the optimum.
  EXPECT_LE(result.tour.cost(), result.stats.stages.front().cost + 1e-9);
  EXPECT_EQ(solver.name(), "bnb");
}

TEST(BranchAndBoundSolver, ExhaustedBudgetSkipsMatrixAndSearch) {
  const Instance instance = generateUniformInstance(30, 1000, 5);
  const BranchAndBoundSolver solver(makeDefaultPipeline());
  SolveOptions options;
  options.timeLimit = std::chrono::milliseconds(0);
  const SolveResult result = solver.solve(instance, options);
  ASSERT_TRUE(result.tour.isValid(instance.size()));
  ASSERT_TRUE(result.stats.search.has_value());
  EXPECT_FALSE(result.stats.search->provenOptimal);
  for (const StageReport& stage : result.stats.stages) {
    EXPECT_EQ(stage.name.rfind("seed ", 0), 0U) << stage.name;
  }
}

TEST(BranchAndBoundSolver, RequiresSeeder) {
  EXPECT_THROW(BranchAndBoundSolver(nullptr), std::invalid_argument);
}

}  // namespace
}  // namespace tsp
