#pragma once

#include <iosfwd>
#include <span>

#include "tsp/geometry.hpp"
#include "tsp/mst.hpp"
#include "tsp/tour.hpp"

namespace tsp {

/// Draws the spanning tree with vertices coloured by zone. Coordinates are scaled uniformly into
/// a fixed viewBox (y pointing up), so any int32 input renders at the same size.
void writeMstSvg(std::ostream& out, std::span<const Point> points, const MstResult& mst);

/// Draws the closed tour; vertex 0 is highlighted.
void writeTourSvg(std::ostream& out, std::span<const Point> points, const Tour& tour);

}  // namespace tsp
