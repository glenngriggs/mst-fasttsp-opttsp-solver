#pragma once

#include <iosfwd>
#include <string>

#include "tsp/mst.hpp"
#include "tsp/tour.hpp"

namespace tsp {

/// Fixed-point notation with `decimals` digits after the point (at most 100).
[[nodiscard]] std::string formatFixed(double value, int decimals);

/// Fixed-point with two decimals, e.g. 402.07. Does not touch any stream's format state.
[[nodiscard]] std::string formatCost(double cost);

/// Total weight on the first line, then one "u v" edge per line with u < v.
void writeMst(std::ostream& out, const MstResult& mst);

/// Cost on the first line, then the vertex order on one line, each id followed by a space.
void writeTour(std::ostream& out, const Tour& tour);

}  // namespace tsp
