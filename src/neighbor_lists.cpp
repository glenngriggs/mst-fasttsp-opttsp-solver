#include "tsp/neighbor_lists.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace tsp {
namespace {

struct Candidate {
  double squaredDistance;
  std::uint32_t id;
};

[[nodiscard]] bool closer(const Candidate& lhs, const Candidate& rhs) noexcept {
  if (lhs.squaredDistance != rhs.squaredDistance) {
    return lhs.squaredDistance < rhs.squaredDistance;
  }
  return lhs.id < rhs.id;
}

/// Sorted buffer holding the best `capacity` candidates offered so far.
class BestCandidates {
 public:
  explicit BestCandidates(std::size_t capacity) : capacity_(capacity) {
    items_.reserve(capacity + 1);
  }

  void clear() noexcept { items_.clear(); }
  [[nodiscard]] bool full() const noexcept { return items_.size() == capacity_; }
  [[nodiscard]] double worstSquaredDistance() const noexcept {
    return items_.back().squaredDistance;
  }
  [[nodiscard]] const std::vector<Candidate>& items() const noexcept { return items_; }

  void offer(const Candidate& candidate) {
    if (full() && !closer(candidate, items_.back())) {
      return;
    }
    items_.insert(std::upper_bound(items_.begin(), items_.end(), candidate, closer), candidate);
    if (items_.size() > capacity_) {
      items_.pop_back();
    }
  }

 private:
  std::size_t capacity_;
  std::vector<Candidate> items_;
};

/// Grid whose column and row boundaries are quantiles of the x and y coordinates, so every
/// column and every row holds about the same number of points (about two points per cell for
/// uniform input). Unlike equal-width cells, this adapts to the distribution: one far outlier
/// gets a column of its own instead of squeezing every other point into a single cell. Stored in
/// CSR form: the members of cell c are members_[cellStart_[c] .. cellStart_[c + 1]).
class QuantileGrid {
 public:
  explicit QuantileGrid(std::span<const Point> points) {
    const auto side = static_cast<std::size_t>(
        std::ceil(std::sqrt(std::max(1.0, static_cast<double>(points.size()) / 2.0))));
    xBounds_ = quantileBounds(points, side, &Point::x);
    yBounds_ = quantileBounds(points, side, &Point::y);
    columns_ = static_cast<std::int64_t>(xBounds_.size()) + 1;
    rows_ = static_cast<std::int64_t>(yBounds_.size()) + 1;

    cellStart_.assign(static_cast<std::size_t>(columns_ * rows_) + 1, 0);
    std::vector<std::size_t> cellOfPoint(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
      const auto [column, row] = cellOf(points[i]);
      cellOfPoint[i] = index(column, row);
      ++cellStart_[cellOfPoint[i] + 1];
    }
    for (std::size_t cell = 1; cell < cellStart_.size(); ++cell) {
      cellStart_[cell] += cellStart_[cell - 1];
    }
    members_.resize(points.size());
    std::vector<std::size_t> next(cellStart_.begin(), cellStart_.end() - 1);
    for (std::size_t i = 0; i < points.size(); ++i) {
      members_[next[cellOfPoint[i]]++] = static_cast<std::uint32_t>(i);
    }
  }

  struct Cell {
    std::int64_t column;
    std::int64_t row;
  };

  /// Column c holds x in [xBounds_[c - 1], xBounds_[c]), open-ended at both extremes; rows
  /// likewise.
  [[nodiscard]] Cell cellOf(const Point& point) const noexcept {
    const auto slot = [](const std::vector<double>& bounds, std::int32_t value) {
      return std::upper_bound(bounds.begin(), bounds.end(), static_cast<double>(value)) -
             bounds.begin();
    };
    return {slot(xBounds_, point.x), slot(yBounds_, point.y)};
  }

  /// Rings beyond this index lie entirely outside the grid.
  [[nodiscard]] std::int64_t lastRing() const noexcept { return std::max(columns_, rows_); }

  /// A lower bound on the distance from `point` (in cell `center`) to any point in a cell
  /// outside ring `ring`: the distance to the nearest of the four boundary lines enclosing the
  /// ring, ignoring sides beyond which the grid has no cells. +infinity once the ring covers the
  /// whole grid.
  [[nodiscard]] double distanceBeyondRing(const Point& point, Cell center,
                                          std::int64_t ring) const noexcept {
    double reach = std::numeric_limits<double>::infinity();
    const auto limit = [&reach](const std::vector<double>& bounds, std::int64_t cellIndex,
                                std::int64_t ringRadius, double coordinate) {
      const std::int64_t low = cellIndex - ringRadius;  // Cells below `low` hold values < bound.
      if (low >= 1) {
        reach = std::min(reach, coordinate - bounds[static_cast<std::size_t>(low - 1)]);
      }
      const std::int64_t high = cellIndex + ringRadius;  // Cells above hold values >= bound.
      if (high < static_cast<std::int64_t>(bounds.size())) {
        reach = std::min(reach, bounds[static_cast<std::size_t>(high)] - coordinate);
      }
    };
    limit(xBounds_, center.column, ring, static_cast<double>(point.x));
    limit(yBounds_, center.row, ring, static_cast<double>(point.y));
    return reach;
  }

  /// Calls visit(id) for every point in cells at Chebyshev distance exactly `ring` from `center`.
  template <typename Visitor>
  void forEachInRing(Cell center, std::int64_t ring, Visitor&& visit) const {
    if (ring == 0) {
      visitCell(center.column, center.row, visit);
      return;
    }
    const auto visitRow = [&](std::int64_t row, std::int64_t firstColumn, std::int64_t lastColumn) {
      if (row < 0 || row >= rows_) {
        return;
      }
      for (std::int64_t column = std::max<std::int64_t>(firstColumn, 0);
           column <= std::min(lastColumn, columns_ - 1); ++column) {
        visitCell(column, row, visit);
      }
    };
    const auto visitColumn = [&](std::int64_t column, std::int64_t firstRow, std::int64_t lastRow) {
      if (column < 0 || column >= columns_) {
        return;
      }
      for (std::int64_t row = std::max<std::int64_t>(firstRow, 0);
           row <= std::min(lastRow, rows_ - 1); ++row) {
        visitCell(column, row, visit);
      }
    };
    visitRow(center.row - ring, center.column - ring, center.column + ring);
    visitRow(center.row + ring, center.column - ring, center.column + ring);
    visitColumn(center.column - ring, center.row - ring + 1, center.row + ring - 1);
    visitColumn(center.column + ring, center.row - ring + 1, center.row + ring - 1);
  }

 private:
  /// Up to `parts - 1` increasing boundaries splitting the sorted coordinates into `parts`
  /// groups of about equal size. A boundary equal to the previous one or to the minimum would
  /// only delimit an empty slab, so it is skipped: if every point shares one coordinate value,
  /// that axis gets no boundaries at all, and collinear inputs stay fast.
  [[nodiscard]] static std::vector<double> quantileBounds(std::span<const Point> points,
                                                          std::size_t parts,
                                                          std::int32_t Point::*axis) {
    std::vector<std::int32_t> values;
    values.reserve(points.size());
    for (const Point& point : points) {
      values.push_back(point.*axis);
    }
    std::sort(values.begin(), values.end());
    std::vector<double> bounds;
    bounds.reserve(parts);
    for (std::size_t part = 1; part < parts; ++part) {
      const auto bound = static_cast<double>(values[part * values.size() / parts]);
      const double previous = bounds.empty() ? static_cast<double>(values.front()) : bounds.back();
      if (bound > previous) {
        bounds.push_back(bound);
      }
    }
    return bounds;
  }

  [[nodiscard]] std::size_t index(std::int64_t column, std::int64_t row) const noexcept {
    return static_cast<std::size_t>(row * columns_ + column);
  }

  template <typename Visitor>
  void visitCell(std::int64_t column, std::int64_t row, Visitor& visit) const {
    const std::size_t cell = index(column, row);
    for (std::size_t slot = cellStart_[cell]; slot < cellStart_[cell + 1]; ++slot) {
      visit(members_[slot]);
    }
  }

  std::vector<double> xBounds_;
  std::vector<double> yBounds_;
  std::int64_t columns_ = 1;
  std::int64_t rows_ = 1;
  std::vector<std::size_t> cellStart_;
  std::vector<std::uint32_t> members_;
};

}  // namespace

NeighborLists::NeighborLists(std::span<const Point> points, std::size_t k)
    : vertexCount_(points.size()), k_(points.empty() ? 0 : std::min(k, points.size() - 1)) {
  if (points.size() > std::numeric_limits<std::uint32_t>::max()) {
    throw std::length_error("NeighborLists supports at most 2^32 - 1 points");
  }
  if (k_ == 0) {
    return;
  }

  ids_.resize(vertexCount_ * k_);
  const QuantileGrid grid(points);
  BestCandidates best(k_);
  for (std::size_t vertex = 0; vertex < vertexCount_; ++vertex) {
    best.clear();
    const Point& origin = points[vertex];
    const QuantileGrid::Cell center = grid.cellOf(origin);
    for (std::int64_t ring = 0; ring <= grid.lastRing(); ++ring) {
      grid.forEachInRing(center, ring, [&](std::uint32_t other) {
        if (other != vertex) {
          best.offer({squaredDistance(origin, points[other]), other});
        }
      });
      // Stop only when no point outside this ring could be closer or tie (ties go by id).
      const double reach = grid.distanceBeyondRing(origin, center, ring);
      if (best.full() && best.worstSquaredDistance() < reach * reach) {
        break;
      }
    }
    std::uint32_t* out = ids_.data() + vertex * k_;
    for (const Candidate& candidate : best.items()) {
      *out++ = candidate.id;
    }
  }
}

}  // namespace tsp
