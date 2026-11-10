#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tsp {

/// Disjoint-set forest with union by rank and path compression: any sequence of m operations
/// on n elements runs in O(m * alpha(n)), effectively constant time per operation.
class UnionFind {
 public:
  explicit UnionFind(std::size_t size);

  /// Representative of the set containing `element`; flattens the path it walks.
  [[nodiscard]] std::size_t find(std::size_t element);

  /// Merges the sets of `a` and `b`. Returns false if they were already the same set.
  bool unite(std::size_t a, std::size_t b);

  [[nodiscard]] bool connected(std::size_t a, std::size_t b) { return find(a) == find(b); }
  [[nodiscard]] std::size_t size() const noexcept { return parent_.size(); }
  [[nodiscard]] std::size_t componentCount() const noexcept { return components_; }

 private:
  std::vector<std::size_t> parent_;
  std::vector<std::uint8_t> rank_;  // Rank is at most log2(size), so a byte suffices.
  std::size_t components_;
};

}  // namespace tsp
