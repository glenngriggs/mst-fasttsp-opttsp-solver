#pragma once

#include <cstddef>
#include <cstdint>

#include "tsp/instance.hpp"

namespace tsp {

/// n points drawn uniformly from the square [-halfWidth, halfWidth]^2 with a seeded 64-bit
/// Mersenne Twister. Reproducible for a given seed on a given standard library; used by tests,
/// benchmarks and documentation.
[[nodiscard]] Instance generateUniformInstance(std::size_t n, std::int32_t halfWidth,
                                               std::uint64_t seed);

}  // namespace tsp
