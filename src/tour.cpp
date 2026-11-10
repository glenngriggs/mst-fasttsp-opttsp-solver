#include "tsp/tour.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace tsp {

Tour::Tour(std::vector<std::size_t> order) : order_(std::move(order)) {
  const auto start = std::find(order_.begin(), order_.end(), std::size_t{0});
  if (start != order_.end()) {
    std::rotate(order_.begin(), start, order_.end());
  }
}

const char* Tour::findViolation(std::size_t vertexCount) const {
  if (order_.size() != vertexCount) {
    return "tour length differs from the vertex count";
  }
  if (vertexCount == 0) {
    return nullptr;
  }
  if (order_.front() != 0) {
    return "tour does not start at vertex 0";
  }
  std::vector<bool> seen(vertexCount, false);
  for (const std::size_t vertex : order_) {
    if (vertex >= vertexCount) {
      return "tour contains an out-of-range vertex";
    }
    if (seen[vertex]) {
      return "tour visits a vertex twice";
    }
    seen[vertex] = true;
  }
  return nullptr;
}

bool Tour::isValid(std::size_t vertexCount) const {
  return findViolation(vertexCount) == nullptr;
}

void Tour::validate(std::size_t vertexCount) const {
  if (const char* violation = findViolation(vertexCount)) {
    throw std::invalid_argument(std::string("invalid tour: ") + violation);
  }
}

}  // namespace tsp
