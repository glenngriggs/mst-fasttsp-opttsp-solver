#pragma once

#include <cstddef>
#include <cstdint>

#include "tsp/instance.hpp"

namespace tsp {

// Uniform points in [-halfWidth, halfWidth]^2. Reproducible for a seed on a given standard library.
[[nodiscard]] Instance generateUniformInstance(std::size_t n, std::int32_t halfWidth,
                                               std::uint64_t seed);

}  // namespace tsp
