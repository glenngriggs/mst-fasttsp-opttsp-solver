#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "tsp/constructors.hpp"
#include "tsp/improvers.hpp"
#include "tsp/solver.hpp"

namespace tsp {

/// One construction heuristic followed by a chain of local-search improvers.
///
/// The chain is repeated until a full pass changes nothing. Each improver can unlock moves for
/// the others (an Or-opt segment move often enables a new 2-opt move), and don't-look bits only
/// re-examine vertices next to a change, so the final pass, which starts every improver with all
/// vertices queued, is what certifies a local optimum. Construction always runs to completion;
/// the time limit in SolveOptions starts when it finishes and bounds the neighbour lists and the
/// improvers.
class HeuristicPipeline final : public Solver {
 public:
  /// Candidate-list size: the single setting for every improver in the chain, which all read
  /// it from ImproveContext::neighbors.
  static constexpr std::size_t kNeighborCount = 10;

  HeuristicPipeline(std::unique_ptr<TourConstructor> constructor,
                    std::vector<std::unique_ptr<TourImprover>> improvers);

  [[nodiscard]] SolveResult solve(const Instance& instance,
                                  const SolveOptions& options) const override;
  /// Components joined by '+', e.g. "insertion+2opt+oropt".
  [[nodiscard]] std::string_view name() const noexcept override { return name_; }

 private:
  std::unique_ptr<TourConstructor> constructor_;
  std::vector<std::unique_ptr<TourImprover>> improvers_;
  std::string name_;
};

/// The FASTTSP default: cheapest insertion, then 2-opt and Or-opt.
[[nodiscard]] std::unique_ptr<HeuristicPipeline> makeDefaultPipeline();

}  // namespace tsp
