#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "tsp/geometry.hpp"
#include "tsp/neighbor_lists.hpp"
#include "tsp/timing.hpp"
#include "tsp/tour.hpp"

namespace tsp {

/// Everything a local-search pass needs besides the tour. The referenced data must outlive it.
/// Improvers try moves towards all neighbors.k() candidates of each vertex.
struct ImproveContext {
  std::span<const Point> points;
  const NeighborLists& neighbors;
  Deadline deadline = Deadline::never();
};

/// Strategy interface for local search. improve() must never lengthen the tour and must leave it
/// valid; it stops at a local optimum or when the deadline expires, whichever comes first.
class TourImprover {
 public:
  TourImprover() = default;
  TourImprover(const TourImprover&) = delete;
  TourImprover& operator=(const TourImprover&) = delete;
  TourImprover(TourImprover&&) = delete;
  TourImprover& operator=(TourImprover&&) = delete;
  virtual ~TourImprover() = default;

  /// Returns true if the tour was changed (and therefore shortened).
  virtual bool improve(Tour& tour, const ImproveContext& context) const = 0;
  [[nodiscard]] virtual std::string_view name() const noexcept = 0;
};

/// 2-opt: replace edges (a, b) and (c, d) with (a, c) and (b, d) by reversing the path b..c.
///
/// - Candidate lists: c ranges over the k nearest neighbours of a, and the scan stops as soon as
///   d(a, c) >= d(a, b), since no improving move can exist beyond that point.
/// - Don't-look bits: a FIFO work queue holds only vertices whose surroundings changed.
/// - O(1) delta evaluation from four edge lengths; the tour is an array plus inverse index, and a
///   move reverses whichever side of the cycle is shorter (at most n/2 swaps).
class TwoOpt final : public TourImprover {
 public:
  bool improve(Tour& tour, const ImproveContext& context) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "2opt"; }
};

/// Or-opt: move a segment of 1-3 consecutive vertices, optionally reversed, to between two
/// adjacent vertices elsewhere in the tour, if one segment end lands next to a near neighbour.
///
/// Works on a doubly linked list (successor/predecessor arrays) so each move is O(1) regardless
/// of how far the segment travels. Uses the same candidate lists and work queue as TwoOpt.
class OrOpt final : public TourImprover {
 public:
  static constexpr std::size_t kMaxSegmentLength = 3;

  bool improve(Tour& tour, const ImproveContext& context) const override;
  [[nodiscard]] std::string_view name() const noexcept override { return "oropt"; }
};

}  // namespace tsp
