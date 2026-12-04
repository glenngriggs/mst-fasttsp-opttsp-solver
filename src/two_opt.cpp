#include <tuple>
#include <utility>
#include <vector>

#include "local_search.hpp"
#include "tsp/improvers.hpp"
#include "tsp/metric.hpp"

namespace tsp {
namespace {

class ArrayTour {
 public:
  explicit ArrayTour(const std::vector<std::size_t>& order)
      : order_(order), position_(order.size()) {
    for (std::size_t i = 0; i < order_.size(); ++i) {
      position_[order_[i]] = i;
    }
  }

  [[nodiscard]] std::size_t next(std::size_t vertex) const noexcept {
    const std::size_t i = position_[vertex] + 1;
    return order_[i == order_.size() ? 0 : i];
  }
  [[nodiscard]] std::size_t prev(std::size_t vertex) const noexcept {
    const std::size_t i = position_[vertex];
    return order_[i == 0 ? order_.size() - 1 : i - 1];
  }

  // Reversing the complementary path gives the same cycle, so the shorter side is reversed.
  void reversePath(std::size_t first, std::size_t last) noexcept {
    const std::size_t n = order_.size();
    std::size_t i = position_[first];
    std::size_t j = position_[last];
    std::size_t length = (j + n - i) % n + 1;
    if (2 * length > n) {
      std::tie(i, j) = std::pair{(j + 1) % n, (i + n - 1) % n};
      length = n - length;
    }
    for (std::size_t step = 0; step < length / 2; ++step) {
      std::swap(order_[i], order_[j]);
      position_[order_[i]] = i;
      position_[order_[j]] = j;
      i = i + 1 == n ? 0 : i + 1;
      j = j == 0 ? n - 1 : j - 1;
    }
  }

  [[nodiscard]] std::vector<std::size_t> release() && { return std::move(order_); }

 private:
  std::vector<std::size_t> order_;
  std::vector<std::size_t> position_;
};

class TwoOptSearch {
 public:
  TwoOptSearch(const Tour& tour, const ImproveContext& context)
      : distance_(context.points), context_(context), tour_(tour.order()), queue_(tour.size()) {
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
      improved |= tryMovesAround(*vertex);
    }
    return improved;
  }

  [[nodiscard]] std::vector<std::size_t> release() && { return std::move(tour_).release(); }

 private:
  // Pairs (a, next a) with (c, next c) and (prev a, a) with (prev c, c) for each neighbor c.
  // Applies the first improving move.
  bool tryMovesAround(std::size_t a) {
    for (const bool forward : {true, false}) {
      const std::size_t b = forward ? tour_.next(a) : tour_.prev(a);
      const double removedAtA = distance_(a, b);
      for (const std::size_t c : context_.neighbors.of(a)) {
        const double joined = distance_(a, c);
        if (joined >= removedAtA) {
          break;  // neighbors are sorted, so no later c can gain either
        }
        const std::size_t d = forward ? tour_.next(c) : tour_.prev(c);
        if (c == b || d == a) {
          continue;  // the edges share a vertex
        }
        const double removed = removedAtA + distance_(c, d);
        const double added = joined + distance_(b, d);
        if (!detail::improves(removed, added)) {
          continue;
        }
        if (forward) {
          tour_.reversePath(b, c);  // a b ... c d  ->  a c ... b d
        } else {
          tour_.reversePath(a, d);  // b a ... d c  ->  b d ... a c
        }
        for (const std::size_t endpoint : {a, b, c, d}) {
          queue_.push(endpoint);
        }
        return true;
      }
    }
    return false;
  }

  EuclideanMetric distance_;
  const ImproveContext& context_;
  ArrayTour tour_;
  detail::WorkQueue queue_;
};

}  // namespace

bool TwoOpt::improve(Tour& tour, const ImproveContext& context) const {
  if (tour.size() < 4) {
    return false;  // every tour on three or fewer vertices is the same cycle
  }
  TwoOptSearch search(tour, context);
  if (!search.run()) {
    return false;
  }
  tour = Tour::fromOrder(std::move(search).release(), EuclideanMetric(context.points));
  return true;
}

}  // namespace tsp
