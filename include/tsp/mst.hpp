#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <vector>

#include "tsp/metric.hpp"
#include "tsp/union_find.hpp"

namespace tsp {

// Normalized so that u < v.
struct Edge {
  std::size_t u = 0;
  std::size_t v = 0;
  double weight = 0.0;
};

struct MstResult {
  double weight = 0.0;
  std::vector<Edge> edges;
};

class DisconnectedGraphError : public std::runtime_error {
 public:
  DisconnectedGraphError() : std::runtime_error("graph is disconnected") {}
};

// Dense O(n^2) Prim, which beats a heap or Kruskal on a complete graph. Each step relaxes and
// selects in one pass over a compacted frontier. Ties go to the lowest vertex id. Keeps its
// buffers between calls so branch and bound can reuse one instance per search.
class PrimMst {
 public:
  // Edge i connects vertex i + 1 to its parent.
  template <Metric M>
  [[nodiscard]] MstResult compute(const M& metric) {
    const double total = run<M, /*kRecordParents=*/true>(metric);
    MstResult result{total, {}};
    const std::size_t n = metric.size();
    result.edges.reserve(n == 0 ? 0 : n - 1);
    for (std::size_t vertex = 1; vertex < n; ++vertex) {
      const std::size_t parent = parent_[vertex];
      result.edges.push_back(
          {std::min(parent, vertex), std::max(parent, vertex), finalKey_[vertex]});
    }
    return result;
  }

  template <Metric M>
  [[nodiscard]] double weight(const M& metric) {
    return run<M, /*kRecordParents=*/false>(metric);
  }

 private:
  template <Metric M, bool kRecordParents>
  double run(const M& metric);

  // Vertices not yet in the tree, indexed by slot.
  std::vector<std::size_t> frontierVertex_;
  std::vector<double> frontierKey_;
  std::vector<std::size_t> frontierParent_;
  std::vector<double> finalKey_;
  std::vector<std::size_t> parent_;
};

template <Metric M, bool kRecordParents>
double PrimMst::run(const M& metric) {
  const std::size_t n = metric.size();
  finalKey_.assign(n, 0.0);
  if constexpr (kRecordParents) {
    parent_.assign(n, 0);
  }
  if (n <= 1) {
    return 0.0;
  }

  frontierVertex_.resize(n - 1);
  std::iota(frontierVertex_.begin(), frontierVertex_.end(), std::size_t{1});
  frontierKey_.assign(n - 1, kInfinity);
  if constexpr (kRecordParents) {
    frontierParent_.assign(n - 1, 0);
  }

  std::size_t newest = 0;
  while (!frontierVertex_.empty()) {
    std::size_t bestSlot = 0;
    double bestKey = kInfinity;
    std::size_t bestVertex = std::numeric_limits<std::size_t>::max();
    for (std::size_t slot = 0; slot < frontierVertex_.size(); ++slot) {
      const std::size_t vertex = frontierVertex_[slot];
      const double candidate = metric(newest, vertex);
      if (candidate < frontierKey_[slot]) {
        frontierKey_[slot] = candidate;
        if constexpr (kRecordParents) {
          frontierParent_[slot] = newest;
        }
      }
      const double key = frontierKey_[slot];
      if (key < bestKey || (key == bestKey && vertex < bestVertex)) {
        bestSlot = slot;
        bestKey = key;
        bestVertex = vertex;
      }
    }
    if (!(bestKey < kInfinity)) {
      throw DisconnectedGraphError();
    }

    newest = bestVertex;
    finalKey_[newest] = bestKey;
    if constexpr (kRecordParents) {
      parent_[newest] = frontierParent_[bestSlot];
      frontierParent_[bestSlot] = frontierParent_.back();
      frontierParent_.pop_back();
    }
    frontierVertex_[bestSlot] = frontierVertex_.back();
    frontierVertex_.pop_back();
    frontierKey_[bestSlot] = frontierKey_.back();
    frontierKey_.pop_back();
  }
  // Summed in vertex order, not insertion order, so the weight does not depend on tie order.
  return std::accumulate(finalKey_.begin(), finalKey_.end(), 0.0);
}

// O(n^2 log n) time and O(n^2) memory on a complete graph. Kept to cross-check Prim.
class KruskalMst {
 public:
  // Edges come back in order of acceptance (non-decreasing weight).
  template <Metric M>
  [[nodiscard]] MstResult compute(const M& metric) const;
};

template <Metric M>
MstResult KruskalMst::compute(const M& metric) const {
  const std::size_t n = metric.size();
  if (n > std::numeric_limits<std::uint32_t>::max()) {
    throw std::length_error("KruskalMst supports at most 2^32 - 1 vertices");
  }

  // 32-bit ids keep each of the n^2/2 records at 16 bytes.
  struct CandidateEdge {
    double weight;
    std::uint32_t u;
    std::uint32_t v;
  };
  std::vector<CandidateEdge> candidates;
  candidates.reserve(n < 2 ? 0 : n * (n - 1) / 2);
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = i + 1; j < n; ++j) {
      const double weight = metric(i, j);
      if (weight < kInfinity) {
        candidates.push_back(
            {weight, static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(j)});
      }
    }
  }
  std::sort(candidates.begin(), candidates.end(),
            [](const CandidateEdge& lhs, const CandidateEdge& rhs) {
              if (lhs.weight != rhs.weight) {
                return lhs.weight < rhs.weight;
              }
              return lhs.u != rhs.u ? lhs.u < rhs.u : lhs.v < rhs.v;
            });

  MstResult result;
  if (n == 0) {
    return result;
  }
  result.edges.reserve(n - 1);
  UnionFind components(n);
  for (const CandidateEdge& edge : candidates) {
    if (result.edges.size() == n - 1) {
      break;
    }
    if (components.unite(edge.u, edge.v)) {
      result.edges.push_back({edge.u, edge.v, edge.weight});
      result.weight += edge.weight;
    }
  }
  if (result.edges.size() != n - 1) {
    throw DisconnectedGraphError();
  }
  return result;
}

}  // namespace tsp
