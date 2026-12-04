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

// Constructs a tour, then repeats the improver chain until a full pass changes nothing, since
// one improver can unlock moves for another. The time limit starts after construction.
class HeuristicPipeline final : public Solver {
 public:
  static constexpr std::size_t kNeighborCount = 10;

  HeuristicPipeline(std::unique_ptr<TourConstructor> constructor,
                    std::vector<std::unique_ptr<TourImprover>> improvers);

  [[nodiscard]] SolveResult solve(const Instance& instance,
                                  const SolveOptions& options) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return name_; }

 private:
  std::unique_ptr<TourConstructor> constructor_;
  std::vector<std::unique_ptr<TourImprover>> improvers_;
  std::string name_;
};

[[nodiscard]] std::unique_ptr<HeuristicPipeline> makeDefaultPipeline();

}  // namespace tsp
