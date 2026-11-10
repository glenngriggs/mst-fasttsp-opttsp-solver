#pragma once

#include <cstddef>
#include <iosfwd>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "tsp/geometry.hpp"

namespace tsp {

/// Raised when problem input is malformed; what() describes the problem for the user.
class InputError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// An immutable set of vertices. Vertex ids are their indices in input order.
class Instance {
 public:
  Instance() = default;
  explicit Instance(std::vector<Point> points) noexcept : points_(std::move(points)) {}

  /// Reads "N" followed by N whitespace-separated "x y" pairs. Throws InputError on a negative,
  /// missing or malformed count, truncated input, malformed numbers, or coordinates outside the
  /// int32 range. Anything after the N-th pair is ignored.
  [[nodiscard]] static Instance parse(std::istream& in);

  [[nodiscard]] std::size_t size() const noexcept { return points_.size(); }
  [[nodiscard]] std::span<const Point> points() const noexcept { return points_; }

 private:
  std::vector<Point> points_;
};

}  // namespace tsp
