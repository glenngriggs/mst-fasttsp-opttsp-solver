#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "tsp/geometry.hpp"

namespace tsp {

/// The k nearest neighbours of every vertex, closest first (ties by lower id).
///
/// Local search only considers moves that create an edge to one of these candidates, which turns
/// an O(n^2) neighbourhood scan into O(n k). Built with a grid whose column and row boundaries
/// are coordinate quantiles (about sqrt(n/2) per axis), so outliers and clusters do not pile
/// most points into one cell: each query scans rings of cells outward until the k-th best
/// distance is closer than any unscanned cell. Inputs whose points are spread over the plane
/// cost about O(n log n + n k log k); the worst case is many points sharing one coordinate value
/// on both axes (e.g. all identical), where cells cannot separate them and a query degrades to
/// O(n). Ids are stored as 32-bit integers in one flat array, halving the memory traffic of the
/// hot local-search loops.
class NeighborLists {
 public:
  NeighborLists() = default;
  NeighborLists(std::span<const Point> points, std::size_t k);

  [[nodiscard]] std::size_t size() const noexcept { return vertexCount_; }
  /// Neighbours per vertex: min(requested k, n - 1).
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
