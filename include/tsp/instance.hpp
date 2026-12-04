#pragma once

#include <cstddef>
#include <iosfwd>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "tsp/geometry.hpp"

namespace tsp {

class InputError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

class Instance {
 public:
  Instance() = default;
  explicit Instance(std::vector<Point> points) noexcept : points_(std::move(points)) {}

  // Anything after the N-th pair is ignored.
  [[nodiscard]] static Instance parse(std::istream& in);

  [[nodiscard]] std::size_t size() const noexcept { return points_.size(); }
  [[nodiscard]] std::span<const Point> points() const noexcept { return points_; }

 private:
  std::vector<Point> points_;
};

}  // namespace tsp
