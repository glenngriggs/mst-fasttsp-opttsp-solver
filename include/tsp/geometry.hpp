#pragma once

#include <cmath>
#include <cstdint>

namespace tsp {

struct Point {
  std::int32_t x = 0;
  std::int32_t y = 0;

  friend constexpr bool operator==(const Point&, const Point&) noexcept = default;
};

enum class Zone : std::uint8_t {
  kSafe,
  kWild,    // x < 0 and y < 0
  kBorder,  // origin and the negative half-axes
};

[[nodiscard]] constexpr Zone classifyZone(Point p) noexcept {
  const bool onNegativeXAxis = p.x < 0 && p.y == 0;
  const bool onNonPositiveYAxis = p.x == 0 && p.y <= 0;
  if (onNegativeXAxis || onNonPositiveYAxis) {
    return Zone::kBorder;
  }
  if (p.x < 0 && p.y < 0) {
    return Zone::kWild;
  }
  return Zone::kSafe;
}

// Wild and safe vertices connect only through a border vertex.
[[nodiscard]] constexpr bool edgeAllowed(Zone a, Zone b) noexcept {
  return a == b || a == Zone::kBorder || b == Zone::kBorder;
}

// An int32 difference needs 33 bits and the sum of squares up to 65, so the squares are taken in
// double. Differences convert exactly, so the result is exact whenever it is below 2^53.
[[nodiscard]] constexpr double squaredDistance(Point a, Point b) noexcept {
  const auto dx = static_cast<double>(std::int64_t{a.x} - std::int64_t{b.x});
  const auto dy = static_cast<double>(std::int64_t{a.y} - std::int64_t{b.y});
  return dx * dx + dy * dy;
}

[[nodiscard]] inline double euclideanDistance(Point a, Point b) noexcept {
  return std::sqrt(squaredDistance(a, b));
}

}  // namespace tsp
