#include "tsp/solver_factory.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "tsp/generator.hpp"

namespace tsp {
namespace {

std::vector<std::string> names(const std::vector<SolverFactory::Description>& descriptions) {
  std::vector<std::string> result;
  for (const auto& description : descriptions) {
    result.push_back(description.name);
  }
  return result;
}

TEST(SolverFactory, ListsBuiltinsInRegistrationOrder) {
  const SolverFactory factory = SolverFactory::withBuiltins();
  EXPECT_EQ(names(factory.constructors()),
            (std::vector<std::string>{"nn", "insertion", "farthest"}));
  EXPECT_EQ(names(factory.improvers()), (std::vector<std::string>{"2opt", "oropt"}));
  EXPECT_EQ(names(factory.solvers()), (std::vector<std::string>{"bnb", "heldkarp"}));
}

TEST(SolverFactory, CreatesEveryDocumentedSpec) {
  const SolverFactory factory = SolverFactory::withBuiltins();
  const Instance instance = generateUniformInstance(12, 1000, 3);
  for (const char* spec : {"nn", "insertion", "farthest", "nn+2opt", "insertion+2opt",
                           "insertion+2opt+oropt", "farthest+oropt+2opt", "bnb", "heldkarp"}) {
    const std::unique_ptr<Solver> solver = factory.create(spec);
    ASSERT_NE(solver, nullptr) << spec;
    EXPECT_EQ(solver->name(), spec);
    EXPECT_TRUE(solver->solve(instance, {}).tour.isValid(instance.size())) << spec;
  }
}

TEST(SolverFactory, ExactSolversAgree) {
  const SolverFactory factory = SolverFactory::withBuiltins();
  const Instance instance = generateUniformInstance(10, 1000, 5);
  const double bnb = factory.create("bnb")->solve(instance, {}).tour.cost();
  const double heldKarp = factory.create("heldkarp")->solve(instance, {}).tour.cost();
  EXPECT_NEAR(bnb, heldKarp, 1e-9);
}

TEST(SolverFactory, RejectsUnknownSpecs) {
  const SolverFactory factory = SolverFactory::withBuiltins();
  for (const char* spec :
       {"", "foo", "2opt", "nn+", "+nn", "nn+foo", "nn++2opt", "bnb+2opt", "NN"}) {
    EXPECT_THROW((void)factory.create(spec), UnknownAlgorithmError) << '"' << spec << '"';
  }
}

TEST(SolverFactory, ErrorCarriesSpec) {
  try {
    (void)SolverFactory::withBuiltins().create("nn+magic");
    FAIL() << "expected UnknownAlgorithmError";
  } catch (const UnknownAlgorithmError& error) {
    EXPECT_EQ(error.spec(), "nn+magic");
    EXPECT_STREQ(error.what(), "unknown algorithm 'nn+magic'");
  }
}

TEST(SolverFactory, AcceptsCustomRegistrations) {
  SolverFactory factory;
  factory.addConstructor("greedy", "test constructor",
                         [] { return std::make_unique<NearestNeighbor>(); });
  factory.addImprover("polish", "test improver", [] { return std::make_unique<TwoOpt>(); });
  const std::unique_ptr<Solver> solver = factory.create("greedy+polish");
  // The pipeline is named after the components' own names.
  EXPECT_EQ(solver->name(), "nn+2opt");
  EXPECT_THROW((void)factory.create("insertion"), UnknownAlgorithmError);
}

}  // namespace
}  // namespace tsp
