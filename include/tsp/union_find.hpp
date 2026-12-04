#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tsp {

// Union by rank with path compression.
class UnionFind {
 public:
  explicit UnionFind(std::size_t size);

  [[nodiscard]] std::size_t find(std::size_t element);

  // Returns false if a and b were already in the same set.
  bool unite(std::size_t a, std::size_t b);

  [[nodiscard]] bool connected(std::size_t a, std::size_t b) { return find(a) == find(b); }
  [[nodiscard]] std::size_t size() const noexcept { return parent_.size(); }
  [[nodiscard]] std::size_t componentCount() const noexcept { return components_; }

 private:
  std::vector<std::size_t> parent_;
  std::vector<std::uint8_t> rank_;  // rank <= log2(size), so a byte is enough
  std::size_t components_;
};

}  // namespace tsp
