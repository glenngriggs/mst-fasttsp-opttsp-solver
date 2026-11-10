#include "tsp/union_find.hpp"

#include <numeric>
#include <utility>

namespace tsp {

UnionFind::UnionFind(std::size_t size) : parent_(size), rank_(size, 0), components_(size) {
  std::iota(parent_.begin(), parent_.end(), std::size_t{0});
}

std::size_t UnionFind::find(std::size_t element) {
  std::size_t root = element;
  while (parent_[root] != root) {
    root = parent_[root];
  }
  while (parent_[element] != root) {
    element = std::exchange(parent_[element], root);
  }
  return root;
}

bool UnionFind::unite(std::size_t a, std::size_t b) {
  std::size_t rootA = find(a);
  std::size_t rootB = find(b);
  if (rootA == rootB) {
    return false;
  }
  if (rank_[rootA] < rank_[rootB]) {
    std::swap(rootA, rootB);
  }
  parent_[rootB] = rootA;
  if (rank_[rootA] == rank_[rootB]) {
    ++rank_[rootA];
  }
  --components_;
  return true;
}

}  // namespace tsp
