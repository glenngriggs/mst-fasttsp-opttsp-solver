#include "tsp/output.hpp"

#include <array>
#include <charconv>
#include <ostream>
#include <string>

namespace tsp {

std::string formatFixed(double value, int decimals) {
  // Large enough for any double in fixed notation (at most 309 integer digits plus decimals),
  // so to_chars cannot fail for the precisions used here.
  std::array<char, 512> buffer{};
  const std::to_chars_result result = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
                                                    value, std::chars_format::fixed, decimals);
  return {buffer.data(), result.ptr};
}

std::string formatCost(double cost) {
  return formatFixed(cost, 2);
}

void writeMst(std::ostream& out, const MstResult& mst) {
  std::string text = formatCost(mst.weight);
  text += '\n';
  for (const Edge& edge : mst.edges) {
    text += std::to_string(edge.u);
    text += ' ';
    text += std::to_string(edge.v);
    text += '\n';
  }
  out << text;
}

void writeTour(std::ostream& out, const Tour& tour) {
  std::string text = formatCost(tour.cost());
  text += '\n';
  for (const std::size_t vertex : tour.order()) {
    text += std::to_string(vertex);
    text += ' ';
  }
  text += '\n';
  out << text;
}

}  // namespace tsp
