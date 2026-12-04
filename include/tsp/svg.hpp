#pragma once

#include <iosfwd>
#include <span>

#include "tsp/geometry.hpp"
#include "tsp/mst.hpp"
#include "tsp/tour.hpp"

namespace tsp {

// Vertices are colored by zone. Coordinates are scaled to a fixed size with y pointing up.
void writeMstSvg(std::ostream& out, std::span<const Point> points, const MstResult& mst);

void writeTourSvg(std::ostream& out, std::span<const Point> points, const Tour& tour);

}  // namespace tsp
