#include "tsp/pipeline.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "tsp/neighbor_lists.hpp"

namespace tsp {

HeuristicPipeline::HeuristicPipeline(std::unique_ptr<TourConstructor> constructor,
                                     std::vector<std::unique_ptr<TourImprover>> improvers)
    : constructor_(std::move(constructor)), improvers_(std::move(improvers)) {
  if (!constructor_) {
    throw std::invalid_argument("HeuristicPipeline requires a tour constructor");
  }
  name_ = constructor_->name();
  for (const auto& improver : improvers_) {
    if (!improver) {
      throw std::invalid_argument("HeuristicPipeline improvers must not be null");
    }
    name_ += '+';
    name_ += improver->name();
  }
}

SolveResult HeuristicPipeline::solve(const Instance& instance, const SolveOptions& options) const {
  SolveResult result;
  Stopwatch stopwatch;
  result.tour = constructor_->construct(instance);
  result.stats.stages.push_back(
      {std::string(constructor_->name()), result.tour.cost(), stopwatch.elapsed()});
  if (improvers_.empty()) {
    return result;
  }

  // The budget covers improvement only: however long construction took, the improvers get it.
  const Deadline deadline = options.startClock();
  stopwatch.restart();
  const NeighborLists neighbors(instance.points(), kNeighborCount);
  result.stats.stages.push_back({"neighbor lists", result.tour.cost(), stopwatch.elapsed()});

  const ImproveContext context{instance.points(), neighbors, deadline};
  bool changed = true;
  for (int pass = 1; changed && !deadline.expired(); ++pass) {
    changed = false;
    for (const auto& improver : improvers_) {
      stopwatch.restart();
      changed |= improver->improve(result.tour, context);
      result.stats.stages.push_back(
          {std::string(improver->name()) + " pass " + std::to_string(pass), result.tour.cost(),
           stopwatch.elapsed()});
    }
  }
  return result;
}

std::unique_ptr<HeuristicPipeline> makeDefaultPipeline() {
  std::vector<std::unique_ptr<TourImprover>> improvers;
  improvers.push_back(std::make_unique<TwoOpt>());
  improvers.push_back(std::make_unique<OrOpt>());
  return std::make_unique<HeuristicPipeline>(std::make_unique<CheapestInsertion>(),
                                             std::move(improvers));
}

}  // namespace tsp
