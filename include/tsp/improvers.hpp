#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "tsp/geometry.hpp"
#include "tsp/neighbor_lists.hpp"
#include "tsp/timing.hpp"
#include "tsp/tour.hpp"

namespace tsp {

struct ImproveContext {
  std::span<const Point> points;
  const NeighborLists& neighbors;
  Deadline deadline = Deadline::never();
};

// improve() never lengthens the tour. It stops at a local optimum or the deadline.
class TourImprover {
 public:
  TourImprover() = default;
  TourImprover(const TourImprover&) = delete;
  TourImprover& operator=(const TourImprover&) = delete;
  TourImprover(TourImprover&&) = delete;
  TourImprover& operator=(TourImprover&&) = delete;
  virtual ~TourImprover() = default;

  // Returns true if the tour changed.
  virtual bool improve(Tour& tour, const ImproveContext& context) const = 0;
  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

// Replaces edges (a, b) and (c, d) with (a, c) and (b, d), with c drawn from a's neighbor list.
class TwoOpt final : public TourImprover {
 public:
  bool improve(Tour& tour, const ImproveContext& context) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "2opt"; }
};

// Moves a segment of 1-3 vertices, possibly reversed, next to a near neighbor of one of its ends.
class OrOpt final : public TourImprover {
 public:
  static constexpr std::size_t kMaxSegmentLength = 3;

  bool improve(Tour& tour, const ImproveContext& context) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "oropt"; }
};

}  // namespace tsp
