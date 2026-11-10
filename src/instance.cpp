#include "tsp/instance.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <istream>
#include <limits>
#include <string>
#include <utility>

namespace tsp {
namespace {

// Caps the up-front reservation so a bogus huge count fails on truncated input, not on reserve().
constexpr std::size_t kMaxReservation = std::size_t{1} << 20;

[[nodiscard]] bool fitsInt32(long long value) noexcept {
  return value >= std::numeric_limits<std::int32_t>::min() &&
         value <= std::numeric_limits<std::int32_t>::max();
}

}  // namespace

Instance Instance::parse(std::istream& in) {
  long long count = 0;
  if (!(in >> count)) {
    throw InputError("expected a vertex count");
  }
  // operator>> stops at the first non-digit, so "2.5" or "2x" would otherwise read as 2.
  if (const int next = in.peek();
      next != std::char_traits<char>::eof() && std::isspace(next) == 0) {
    throw InputError("malformed vertex count");
  }
  if (count < 0) {
    throw InputError("vertex count must be non-negative, got " + std::to_string(count));
  }

  const auto expected = static_cast<std::size_t>(count);
  std::vector<Point> points;
  points.reserve(std::min(expected, kMaxReservation));
  for (std::size_t vertex = 0; vertex < expected; ++vertex) {
    long long x = 0;
    long long y = 0;
    if (!(in >> x >> y)) {
      if (in.eof()) {
        throw InputError("expected " + std::to_string(expected) +
                         " vertices but input ended after " + std::to_string(vertex));
      }
      throw InputError("malformed coordinates for vertex " + std::to_string(vertex));
    }
    if (!fitsInt32(x) || !fitsInt32(y)) {
      throw InputError("coordinates of vertex " + std::to_string(vertex) +
                       " are outside the 32-bit integer range");
    }
    points.push_back({static_cast<std::int32_t>(x), static_cast<std::int32_t>(y)});
  }
  return Instance(std::move(points));
}

}  // namespace tsp
