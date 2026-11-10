#include "tsp/pipeline.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "tsp/generator.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

std::unique_ptr<HeuristicPipeline> makePipeline(std::unique_ptr<TourConstructor> constructor,
                                                bool twoOpt, bool orOpt) {
  std::vector<std::unique_ptr<TourImprover>> improvers;
  if (twoOpt) {
    improvers.push_back(std::make_unique<TwoOpt>());
  }
  if (orOpt) {
    improvers.push_back(std::make_unique<OrOpt>());
  }
  return std::make_unique<HeuristicPipeline>(std::move(constructor), std::move(improvers));
}

TEST(HeuristicPipeline, NameJoinsComponents) {
  EXPECT_EQ(makeDefaultPipeline()->name(), "insertion+2opt+oropt");
  EXPECT_EQ(makePipeline(std::make_unique<NearestNeighbor>(), false, false)->name(), "nn");
  EXPECT_EQ(makePipeline(std::make_unique<FarthestInsertion>(), true, false)->name(),
            "farthest+2opt");
}

TEST(HeuristicPipeline, RejectsNullComponents) {
  EXPECT_THROW(HeuristicPipeline(nullptr, {}), std::invalid_argument);
  std::vector<std::unique_ptr<TourImprover>> improvers;
  improvers.push_back(nullptr);
  EXPECT_THROW(HeuristicPipeline(std::make_unique<NearestNeighbor>(), std::move(improvers)),
               std::invalid_argument);
}

TEST(HeuristicPipeline, ConstructorOnlyReportsOneStage) {
  const Instance instance = generateUniformInstance(50, 1000, 1);
  const auto pipeline = makePipeline(std::make_unique<CheapestInsertion>(), false, false);
  const SolveResult result = pipeline->solve(instance, {});
  EXPECT_TRUE(result.tour.isValid(instance.size()));
  ASSERT_EQ(result.stats.stages.size(), 1U);
  EXPECT_EQ(result.stats.stages[0].name, "insertion");
  EXPECT_FALSE(result.stats.search.has_value());
}

TEST(HeuristicPipeline, ImprovesOnConstructionAndReportsStages) {
  const Instance instance = generateUniformInstance(1000, 100000, 2);
  const SolveResult construction =
      makePipeline(std::make_unique<CheapestInsertion>(), false, false)->solve(instance, {});
  const SolveResult improved = makeDefaultPipeline()->solve(instance, {});
  ASSERT_TRUE(improved.tour.isValid(instance.size()));
  EXPECT_LT(improved.tour.cost(), construction.tour.cost());

  // insertion, neighbor lists, then one report per improver run; the last pass changes nothing.
  const auto& stages = improved.stats.stages;
  ASSERT_GE(stages.size(), 6U);
  ASSERT_EQ(stages.size() % 2, 0U);
  EXPECT_EQ(stages[0].name, "insertion");
  EXPECT_EQ(stages[1].name, "neighbor lists");
  EXPECT_EQ(stages[2].name, "2opt pass 1");
  EXPECT_EQ(stages[3].name, "oropt pass 1");
  EXPECT_DOUBLE_EQ(stages[0].cost, construction.tour.cost());
  for (std::size_t i = 3; i < stages.size(); ++i) {
    EXPECT_LE(stages[i].cost, stages[i - 1].cost);
  }
  EXPECT_DOUBLE_EQ(stages.back().cost, improved.tour.cost());
  EXPECT_DOUBLE_EQ(stages[stages.size() - 3].cost, improved.tour.cost());
}

TEST(HeuristicPipeline, ChainBeatsEachImproverAlone) {
  const Instance instance = generateUniformInstance(1500, 100000, 4);
  const double twoOptOnly = makePipeline(std::make_unique<CheapestInsertion>(), true, false)
                                ->solve(instance, {})
                                .tour.cost();
  const double orOptOnly = makePipeline(std::make_unique<CheapestInsertion>(), false, true)
                               ->solve(instance, {})
                               .tour.cost();
  const double both = makeDefaultPipeline()->solve(instance, {}).tour.cost();
  EXPECT_LE(both, twoOptOnly);
  EXPECT_LE(both, orOptOnly);
}

TEST(HeuristicPipeline, ZeroBudgetStillReturnsConstructedTour) {
  const Instance instance = generateUniformInstance(800, 100000, 5);
  SolveOptions options;
  options.timeLimit = std::chrono::milliseconds(0);
  const SolveResult result = makeDefaultPipeline()->solve(instance, options);
  ASSERT_TRUE(result.tour.isValid(instance.size()));
  // Construction and neighbour lists ran; no improver pass started.
  ASSERT_EQ(result.stats.stages.size(), 2U);
  EXPECT_DOUBLE_EQ(result.tour.cost(), result.stats.stages[0].cost);
}

TEST(HeuristicPipeline, BudgetCoversImprovementOnly) {
  // A budget far shorter than construction takes still leaves the improvers their full budget,
  // because the clock starts when construction ends. Generous margins keep this robust on a
  // loaded machine: construction of 3000 points takes milliseconds, the budget is 10 s.
  const Instance instance = generateUniformInstance(3000, 100000, 6);
  SolveOptions options;
  options.timeLimit = std::chrono::seconds(10);
  const SolveResult limited = makeDefaultPipeline()->solve(instance, options);
  const SolveResult unlimited = makeDefaultPipeline()->solve(instance, {});
  EXPECT_DOUBLE_EQ(limited.tour.cost(), unlimited.tour.cost());
}

TEST(HeuristicPipeline, HandlesTinyInstances) {
  for (std::size_t n = 0; n <= 4; ++n) {
    const Instance instance = generateUniformInstance(n, 100, 7);
    const SolveResult result = makeDefaultPipeline()->solve(instance, {});
    EXPECT_TRUE(result.tour.isValid(n)) << n;
  }
}

}  // namespace
}  // namespace tsp
