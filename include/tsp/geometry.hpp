#pragma once

#include <cmath>
#include <cstdint>

namespace tsp {

/// A vertex location on the 32-bit integer grid.
struct Point {
  std::int32_t x = 0;
  std::int32_t y = 0;

  friend constexpr bool operator==(const Point&, const Point&) noexcept = default;
};

/// Region of the plane a vertex belongs to in the zone-constrained MST.
enum class Zone : std::uint8_t {
  kSafe,    ///< Everything that is neither wild nor border.
  kWild,    ///< Open third quadrant: x < 0 and y < 0.
  kBorder,  ///< The origin and the negative half-axes that separate wild from safe.
};

[[nodiscard]] constexpr Zone classifyZone(Point p) noexcept {
  const bool onNegativeXAxis = p.x < 0 && p.y == 0;
  const bool onNonPositiveYAxis = p.x == 0 && p.y <= 0;  // Includes the origin.
  if (onNegativeXAxis || onNonPositiveYAxis) {
    return Zone::kBorder;
  }
  if (p.x < 0 && p.y < 0) {
    return Zone::kWild;
  }
  return Zone::kSafe;
}

/// Wild and safe vertices may only be connected through a border vertex.
[[nodiscard]] constexpr bool edgeAllowed(Zone a, Zone b) noexcept {
  return a == b || a == Zone::kBorder || b == Zone::kBorder;
}

/// Squared Euclidean distance without overflow for any pair of int32 points.
///
/// A coordinate difference needs 33 bits, so it is formed in int64; a squared component needs up
/// to 64 bits and the sum 65, which no integer type holds. Each difference converts to double
/// exactly (|d| < 2^53), so every square is correctly rounded and the result is exact whenever
/// the true squared distance is below 2^53 (differences up to about 6.7e7).
[[nodiscard]] constexpr double squaredDistance(Point a, Point b) noexcept {
  const auto dx = static_cast<double>(std::int64_t{a.x} - std::int64_t{b.x});
  const auto dy = static_cast<double>(std::int64_t{a.y} - std::int64_t{b.y});
  return dx * dx + dy * dy;
}

[[nodiscard]] inline double euclideanDistance(Point a, Point b) noexcept {
  return std::sqrt(squaredDistance(a, b));
}

}  // namespace tsp
