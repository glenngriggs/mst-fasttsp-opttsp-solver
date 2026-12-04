#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "local_search.hpp"
#include "tsp/improvers.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

// Linked list, so moving a segment is O(1) however far it travels.
class LinkedTour {
 public:
  explicit LinkedTour(const std::vector<std::size_t>& order)
      : next_(order.size()), prev_(order.size()) {
    for (std::size_t i = 0; i < order.size(); ++i) {
      link(order[i], order[i + 1 == order.size() ? 0 : i + 1]);
    }
  }

  [[nodiscard]] std::size_t next(std::size_t vertex) const noexcept { return next_[vertex]; }
  [[nodiscard]] std::size_t prev(std::size_t vertex) const noexcept { return prev_[vertex]; }

  // Moves first..last between `left` and next(left), which must both lie outside the segment.
  void moveSegment(std::size_t first, std::size_t last, std::size_t left, bool reversed) noexcept {
    const std::size_t right = next_[left];
    link(prev_[first], next_[last]);
    if (!reversed) {
      link(left, first);
      link(last, right);
      return;
    }
    for (std::size_t vertex = first;;) {
      const std::size_t following = next_[vertex];
      std::swap(next_[vertex], prev_[vertex]);
      if (vertex == last) {
        break;
      }
      vertex = following;
    }
    link(left, last);
    link(first, right);
  }

  [[nodiscard]] std::vector<std::size_t> toOrder() const {
    std::vector<std::size_t> order;
    order.reserve(next_.size());
    std::size_t vertex = 0;
    do {
      order.push_back(vertex);
      vertex = next_[vertex];
    } while (vertex != 0);
    return order;
  }

 private:
  void link(std::size_t from, std::size_t to) noexcept {
    next_[from] = to;
    prev_[to] = from;
  }

  std::vector<std::size_t> next_;
  std::vector<std::size_t> prev_;
};

struct Segment {
  std::array<std::size_t, OrOpt::kMaxSegmentLength> vertices{};
  std::size_t length = 0;

  [[nodiscard]] std::size_t first() const noexcept { return vertices[0]; }
  [[nodiscard]] std::size_t last() const noexcept { return vertices[length - 1]; }
  [[nodiscard]] bool contains(std::size_t vertex) const noexcept {
    return std::find(vertices.begin(), vertices.begin() + static_cast<std::ptrdiff_t>(length),
                     vertex) != vertices.begin() + static_cast<std::ptrdiff_t>(length);
  }
};

class OrOptSearch {
 public:
  OrOptSearch(const Tour& tour, const ImproveContext& context)
      : distance_(context.points),
        context_(context),
        tour_(tour.order()),
        queue_(tour.size()),
        vertexCount_(tour.size()) {
    for (const std::size_t vertex : tour.order()) {
      queue_.push(vertex);
    }
  }

  bool run() {
    bool improved = false;
    std::size_t steps = 0;
    while (const std::optional<std::size_t> vertex = queue_.pop()) {
      if ((++steps & detail::kDeadlinePollMask) == 0 && context_.deadline.expired()) {
        break;
      }
      improved |= tryMovesFrom(*vertex);
    }
    return improved;
  }

  [[nodiscard]] std::vector<std::size_t> toOrder() const { return tour_.toOrder(); }

 private:
  bool tryMovesFrom(std::size_t start) {
    Segment segment;
    segment.vertices[0] = start;
    segment.length = 1;
    for (;;) {
      // Needs both neighbors of the segment plus at least one more vertex.
      if (vertexCount_ < segment.length + 3) {
        return false;
      }
      if (tryMoveSegment(segment)) {
        return true;
      }
      if (segment.length == OrOpt::kMaxSegmentLength) {
        return false;
      }
      segment.vertices[segment.length] = tour_.next(segment.last());
      ++segment.length;
    }
  }

  bool tryMoveSegment(const Segment& segment) {
    const std::size_t first = segment.first();
    const std::size_t last = segment.last();
    const std::size_t before = tour_.prev(first);
    const std::size_t after = tour_.next(last);
    const double detached = distance_(before, first) + distance_(last, after);
    const double removalGain = detached - distance_(before, after);
    if (removalGain <= 0.0) {
      return false;
    }

    for (const std::size_t endpoint : {first, last}) {
      for (const std::size_t near : context_.neighbors.of(endpoint)) {
        if (distance_(endpoint, near) >= removalGain) {
          break;  // joining already costs more than detaching saves
        }
        if (segment.contains(near)) {
          continue;
        }
        // Try both tour edges at `near`.
        for (const std::size_t left : {tour_.prev(near), near}) {
          const std::size_t right = tour_.next(left);
          if (segment.contains(left) || segment.contains(right)) {
            continue;
          }
          const double bridged = distance_(left, right);
          const double forwardCost = distance_(left, first) + distance_(last, right);
          const double reversedCost = distance_(left, last) + distance_(first, right);
          const bool reversed = reversedCost < forwardCost;
          const double removed = detached + bridged;
          const double added = distance_(before, after) + std::min(forwardCost, reversedCost);
          if (!detail::improves(removed, added)) {
            continue;
          }
          tour_.moveSegment(first, last, left, reversed);
          for (const std::size_t touched : {before, after, first, last, left, right}) {
            queue_.push(touched);
          }
          return true;
        }
      }
      if (segment.length == 1) {
        break;  // first == last, so the other endpoint would repeat this pass
      }
    }
    return false;
  }

  EuclideanMetric distance_;
  const ImproveContext& context_;
  LinkedTour tour_;
  detail::WorkQueue queue_;
  std::size_t vertexCount_;
};

}  // namespace

bool OrOpt::improve(Tour& tour, const ImproveContext& context) const {
  OrOptSearch search(tour, context);
  if (!search.run()) {
    return false;
  }
  tour = Tour::fromOrder(search.toOrder(), EuclideanMetric(context.points));
  return true;
}

}  // namespace tsp
