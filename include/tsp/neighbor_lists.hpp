#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "tsp/geometry.hpp"

namespace tsp {

// The k nearest neighbors of every vertex, closest first, ties by lower id. Many points sharing
// both coordinates degrade a query to O(n). 32-bit ids halve memory traffic in local search.
class NeighborLists {
 public:
  NeighborLists() = default;
  NeighborLists(std::span<const Point> points, std::size_t k);

  [[nodiscard]] std::size_t size() const noexcept { return vertexCount_; }
  // min(requested k, n - 1)
  [[nodiscard]] std::size_t k() const noexcept { return k_; }
  [[nodiscard]] std::span<const std::uint32_t> of(std::size_t vertex) const noexcept {
    return std::span<const std::uint32_t>(ids_).subspan(vertex * k_, k_);
  }

 private:
  std::size_t vertexCount_ = 0;
  std::size_t k_ = 0;
  std::vector<std::uint32_t> ids_;
};

}  // namespace tsp
