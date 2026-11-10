#include "tsp/solver_factory.hpp"

#include <algorithm>
#include <utility>

#include "tsp/branch_and_bound.hpp"
#include "tsp/held_karp.hpp"
#include "tsp/pipeline.hpp"

namespace tsp {

template <typename Maker>
const SolverFactory::Entry<Maker>* SolverFactory::find(const std::vector<Entry<Maker>>& entries,
                                                       std::string_view name) {
  const auto it = std::find_if(entries.begin(), entries.end(), [name](const Entry<Maker>& entry) {
    return entry.description.name == name;
  });
  return it == entries.end() ? nullptr : &*it;
}

template <typename Maker>
std::vector<SolverFactory::Description> SolverFactory::describe(
    const std::vector<Entry<Maker>>& entries) {
  std::vector<Description> descriptions;
  descriptions.reserve(entries.size());
  for (const Entry<Maker>& entry : entries) {
    descriptions.push_back(entry.description);
  }
  return descriptions;
}

SolverFactory SolverFactory::withBuiltins() {
  SolverFactory factory;
  factory.addConstructor("nn", "nearest neighbour walk from vertex 0",
                         [] { return std::make_unique<NearestNeighbor>(); });
  factory.addConstructor("insertion", "insert vertices in index order at the cheapest position",
                         [] { return std::make_unique<CheapestInsertion>(); });
  factory.addConstructor("farthest",
                         "insert the farthest remaining vertex at its cheapest position",
                         [] { return std::make_unique<FarthestInsertion>(); });
  factory.addImprover("2opt", "2-opt with neighbour lists and don't-look bits",
                      [] { return std::make_unique<TwoOpt>(); });
  factory.addImprover("oropt", "Or-opt: relocate segments of 1-3 vertices",
                      [] { return std::make_unique<OrOpt>(); });
  factory.addSolver("bnb",
                    "exact branch and bound with an MST bound, seeded by insertion+2opt+oropt",
                    [] { return std::make_unique<BranchAndBoundSolver>(makeDefaultPipeline()); });
  factory.addSolver("heldkarp", "exact Held-Karp dynamic programme (at most 20 vertices)",
                    [] { return std::make_unique<HeldKarpSolver>(); });
  return factory;
}

void SolverFactory::addConstructor(std::string name, std::string summary, ConstructorMaker make) {
  constructors_.push_back({{std::move(name), std::move(summary)}, std::move(make)});
}

void SolverFactory::addImprover(std::string name, std::string summary, ImproverMaker make) {
  improvers_.push_back({{std::move(name), std::move(summary)}, std::move(make)});
}

void SolverFactory::addSolver(std::string name, std::string summary, SolverMaker make) {
  solvers_.push_back({{std::move(name), std::move(summary)}, std::move(make)});
}

std::unique_ptr<Solver> SolverFactory::create(std::string_view spec) const {
  if (const auto* solver = find(solvers_, spec)) {
    return solver->make();
  }

  std::vector<std::string_view> parts;
  for (std::size_t begin = 0;;) {
    const std::size_t plus = spec.find('+', begin);
    parts.push_back(spec.substr(begin, plus - begin));
    if (plus == std::string_view::npos) {
      break;
    }
    begin = plus + 1;
  }

  const auto* constructor = find(constructors_, parts.front());
  if (constructor == nullptr) {
    throw UnknownAlgorithmError(spec);
  }
  std::vector<std::unique_ptr<TourImprover>> improvers;
  for (std::size_t i = 1; i < parts.size(); ++i) {
    const auto* improver = find(improvers_, parts[i]);
    if (improver == nullptr) {
      throw UnknownAlgorithmError(spec);
    }
    improvers.push_back(improver->make());
  }
  return std::make_unique<HeuristicPipeline>(constructor->make(), std::move(improvers));
}

std::vector<SolverFactory::Description> SolverFactory::constructors() const {
  return describe(constructors_);
}

std::vector<SolverFactory::Description> SolverFactory::improvers() const {
  return describe(improvers_);
}

std::vector<SolverFactory::Description> SolverFactory::solvers() const {
  return describe(solvers_);
}

}  // namespace tsp
