#pragma once

#include <iosfwd>
#include <string>

#include "tsp/mst.hpp"
#include "tsp/tour.hpp"

namespace tsp {

// decimals must be at most 100.
[[nodiscard]] std::string formatFixed(double value, int decimals);

[[nodiscard]] std::string formatCost(double cost);

void writeMst(std::ostream& out, const MstResult& mst);

void writeTour(std::ostream& out, const Tour& tour);

}  // namespace tsp
