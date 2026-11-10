#include "tsp/union_find.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <vector>

namespace tsp {
namespace {

TEST(UnionFind, StartsAsSingletons) {
  UnionFind sets(5);
  EXPECT_EQ(sets.size(), 5U);
  EXPECT_EQ(sets.componentCount(), 5U);
  for (std::size_t i = 0; i < 5; ++i) {
    EXPECT_EQ(sets.find(i), i);
  }
}

TEST(UnionFind, UniteMergesAndReportsRedundantUnions) {
  UnionFind sets(6);
  EXPECT_TRUE(sets.unite(0, 1));
  EXPECT_TRUE(sets.unite(2, 3));
  EXPECT_TRUE(sets.unite(1, 3));
  EXPECT_FALSE(sets.unite(0, 2));
  EXPECT_EQ(sets.componentCount(), 3U);
  EXPECT_TRUE(sets.connected(0, 3));
  EXPECT_FALSE(sets.connected(0, 4));
  EXPECT_EQ(sets.find(0), sets.find(2));
}

TEST(UnionFind, LongChainIsFlattened) {
  constexpr std::size_t kSize = 100000;
  UnionFind sets(kSize);
  for (std::size_t i = 1; i < kSize; ++i) {
    sets.unite(i - 1, i);
  }
  EXPECT_EQ(sets.componentCount(), 1U);
  const std::size_t root = sets.find(kSize - 1);
  for (std::size_t i = 0; i < kSize; ++i) {
    EXPECT_EQ(sets.find(i), root);
  }
}

TEST(UnionFind, AgreesWithNaiveLabelling) {
  constexpr std::size_t kSize = 200;
  UnionFind sets(kSize);
  std::vector<std::size_t> label(kSize);
  for (std::size_t i = 0; i < kSize; ++i) {
    label[i] = i;
  }
  std::mt19937 engine(42);
  std::uniform_int_distribution<std::size_t> pick(0, kSize - 1);
  for (int step = 0; step < 300; ++step) {
    const std::size_t a = pick(engine);
    const std::size_t b = pick(engine);
    const bool merged = sets.unite(a, b);
    EXPECT_EQ(merged, label[a] != label[b]);
    const std::size_t from = label[b];
    for (std::size_t& value : label) {
      if (value == from) {
        value = label[a];
      }
    }
  }
  for (std::size_t a = 0; a < kSize; ++a) {
    for (std::size_t b = 0; b < kSize; b += 7) {
      EXPECT_EQ(sets.connected(a, b), label[a] == label[b]);
    }
  }
}

}  // namespace
}  // namespace tsp
