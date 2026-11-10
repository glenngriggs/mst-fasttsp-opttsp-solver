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

/// An undirected weighted edge, normalized so that u < v.
struct Edge {
  std::size_t u = 0;
  std::size_t v = 0;
  double weight = 0.0;
};

struct MstResult {
  double weight = 0.0;
  std::vector<Edge> edges;
};

/// Thrown when no spanning tree exists because some vertices are unreachable.
class DisconnectedGraphError : public std::runtime_error {
 public:
  DisconnectedGraphError() : std::runtime_error("graph is disconnected") {}
};

/// Dense Prim's algorithm: O(n^2) time, O(n) memory, edge weights evaluated on the fly.
///
/// On a complete graph E = n^2/2, so a heap-based Prim (O(E log V)) or Kruskal (sort E edges)
/// is asymptotically slower and needs O(n^2) memory for the edge list. Each iteration here is a
/// single fused pass that relaxes every frontier vertex against the newest tree vertex and picks
/// the next closest one. The frontier is stored as parallel arrays that are compacted with
/// swap-and-pop, so the hot loop streams over contiguous memory and shrinks every iteration.
///
/// Ties are broken toward the lowest vertex id, so the tree is independent of frontier order.
/// The object owns its scratch buffers; reusing one instance (as branch and bound does for every
/// node) performs no allocation after warm-up.
class PrimMst {
 public:
  /// Full tree. Edge i connects vertex i + 1 to its parent; weight is summed in vertex order.
  /// Throws DisconnectedGraphError if some vertex is only reachable through infinite edges.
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

  /// Tree weight only; skips edge bookkeeping. Used as the branch-and-bound lower bound.
  template <Metric M>
  [[nodiscard]] double weight(const M& metric) {
    return run<M, /*kRecordParents=*/false>(metric);
  }

 private:
  template <Metric M, bool kRecordParents>
  double run(const M& metric);

  // Frontier (vertices not yet in the tree), stored as parallel arrays indexed by slot.
  std::vector<std::size_t> frontierVertex_;
  std::vector<double> frontierKey_;
  std::vector<std::size_t> frontierParent_;
  // Final attachment weight and parent of each vertex, indexed by vertex id.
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

  std::size_t newest = 0;  // Vertex 0 seeds the tree.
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
  // Summed in vertex order (not insertion order) so the printed weight is reproducible
  // regardless of how ties in the frontier were resolved.
  return std::accumulate(finalKey_.begin(), finalKey_.end(), 0.0);
}

/// Kruskal's algorithm over the explicit list of finite edges: O(n^2 log n) time and O(n^2)
/// memory on a complete graph. Kept as an independent implementation to cross-validate Prim and
/// to quantify why Prim is the better fit for dense geometric graphs.
class KruskalMst {
 public:
  /// Edges are returned in the order they were accepted (non-decreasing weight).
  /// Throws DisconnectedGraphError if the finite edges do not span every vertex.
  template <Metric M>
  [[nodiscard]] MstResult compute(const M& metric) const;
};

template <Metric M>
MstResult KruskalMst::compute(const M& metric) const {
  const std::size_t n = metric.size();
  if (n > std::numeric_limits<std::uint32_t>::max()) {
    throw std::length_error("KruskalMst supports at most 2^32 - 1 vertices");
  }

  // 16-byte records (two 32-bit ids and the weight) keep the n^2/2 edge array compact.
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
