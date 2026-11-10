#include "tsp/svg.hpp"

#include <algorithm>
#include <array>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>

#include "tsp/output.hpp"

namespace tsp {
namespace {

constexpr double kDrawingSize = 1000.0;  // Longest side of the plotted area, in SVG units.
constexpr double kMargin = 30.0;
constexpr double kCaptionHeight = 40.0;

constexpr std::string_view kEdgeColor = "#868e96";
constexpr std::string_view kTourColor = "#1c7ed6";
constexpr std::string_view kVertexColor = "#343a40";
constexpr std::string_view kStartColor = "#e03131";

struct ZoneStyle {
  Zone zone;
  std::string_view label;
  std::string_view color;
};
constexpr std::array kZoneStyles{
    ZoneStyle{Zone::kSafe, "safe", "#2f9e44"},
    ZoneStyle{Zone::kWild, "wild", "#e8590c"},
    ZoneStyle{Zone::kBorder, "border", "#1c7ed6"},
};

/// Maps input coordinates into SVG space: uniform scale, y flipped so north is up.
class Viewport {
 public:
  explicit Viewport(std::span<const Point> points) {
    double maxX = 0.0;
    double minY = 0.0;
    if (!points.empty()) {
      minX_ = maxX = static_cast<double>(points.front().x);
      minY = maxY_ = static_cast<double>(points.front().y);
    }
    for (const Point& point : points) {
      minX_ = std::min(minX_, static_cast<double>(point.x));
      maxX = std::max(maxX, static_cast<double>(point.x));
      minY = std::min(minY, static_cast<double>(point.y));
      maxY_ = std::max(maxY_, static_cast<double>(point.y));
    }
    const double extent = std::max(maxX - minX_, maxY_ - minY);
    scale_ = extent > 0.0 ? kDrawingSize / extent : 1.0;
    width_ = (maxX - minX_) * scale_ + 2.0 * kMargin;
    height_ = (maxY_ - minY) * scale_ + 2.0 * kMargin + kCaptionHeight;
    width_ = std::max(width_, 400.0);
  }

  [[nodiscard]] double x(const Point& point) const noexcept {
    return kMargin + (static_cast<double>(point.x) - minX_) * scale_;
  }
  [[nodiscard]] double y(const Point& point) const noexcept {
    return kCaptionHeight + kMargin + (maxY_ - static_cast<double>(point.y)) * scale_;
  }
  [[nodiscard]] double width() const noexcept { return width_; }
  [[nodiscard]] double height() const noexcept { return height_; }

 private:
  double minX_ = 0.0;
  double maxY_ = 0.0;
  double scale_ = 1.0;
  double width_ = 0.0;
  double height_ = 0.0;
};

[[nodiscard]] double vertexRadius(std::size_t vertexCount) noexcept {
  if (vertexCount <= 50) {
    return 5.0;
  }
  if (vertexCount <= 500) {
    return 3.5;
  }
  return vertexCount <= 5000 ? 1.8 : 1.0;
}

void openDocument(std::ostringstream& svg, const Viewport& viewport, std::string_view caption) {
  svg << std::fixed << std::setprecision(1);
  svg << R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 )" << viewport.width() << ' '
      << viewport.height() << "\" width=\"" << viewport.width() << "\" height=\""
      << viewport.height() << "\">\n";
  svg << "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
  svg << "<text x=\"" << kMargin << "\" y=\"" << kCaptionHeight - 12.0
      << R"(" font-family="Helvetica, Arial, sans-serif" font-size="18" fill="#212529">)" << caption
      << "</text>\n";
}

void writeCircle(std::ostringstream& svg, const Viewport& viewport, const Point& point,
                 double radius) {
  svg << "<circle cx=\"" << viewport.x(point) << "\" cy=\"" << viewport.y(point) << "\" r=\""
      << radius << "\"/>\n";
}

}  // namespace

void writeMstSvg(std::ostream& out, std::span<const Point> points, const MstResult& mst) {
  const Viewport viewport(points);
  std::ostringstream svg;
  openDocument(svg, viewport,
               "Minimum spanning tree: " + std::to_string(points.size()) + " vertices, weight " +
                   formatCost(mst.weight));

  svg << "<g stroke=\"" << kEdgeColor << "\" stroke-width=\"1.2\" stroke-linecap=\"round\">\n";
  for (const Edge& edge : mst.edges) {
    svg << "<line x1=\"" << viewport.x(points[edge.u]) << "\" y1=\"" << viewport.y(points[edge.u])
        << "\" x2=\"" << viewport.x(points[edge.v]) << "\" y2=\"" << viewport.y(points[edge.v])
        << "\"/>\n";
  }
  svg << "</g>\n";

  const double radius = vertexRadius(points.size());
  for (const ZoneStyle& style : kZoneStyles) {
    svg << "<g fill=\"" << style.color << "\">\n";
    for (const Point& point : points) {
      if (classifyZone(point) == style.zone) {
        writeCircle(svg, viewport, point, radius);
      }
    }
    svg << "</g>\n";
  }

  // Legend in the caption row, right-aligned.
  double legendX = viewport.width() - kMargin - 210.0;
  for (const ZoneStyle& style : kZoneStyles) {
    svg << "<circle cx=\"" << legendX << "\" cy=\"" << kCaptionHeight - 18.0 << R"(" r="6" fill=")"
        << style.color << "\"/>\n";
    svg << "<text x=\"" << legendX + 10.0 << "\" y=\"" << kCaptionHeight - 12.0
        << R"(" font-family="Helvetica, Arial, sans-serif" font-size="15" fill="#495057">)"
        << style.label << "</text>\n";
    legendX += 70.0;
  }
  svg << "</svg>\n";
  out << svg.str();
}

void writeTourSvg(std::ostream& out, std::span<const Point> points, const Tour& tour) {
  const Viewport viewport(points);
  std::ostringstream svg;
  openDocument(
      svg, viewport,
      "Tour: " + std::to_string(points.size()) + " vertices, length " + formatCost(tour.cost()));

  if (!tour.empty()) {
    svg << R"(<polygon fill="none" stroke=")" << kTourColor
        << R"(" stroke-width="1.6" stroke-linejoin="round" points=")";
    for (const std::size_t vertex : tour.order()) {
      svg << viewport.x(points[vertex]) << ',' << viewport.y(points[vertex]) << ' ';
    }
    svg << "\"/>\n";
  }

  const double radius = vertexRadius(points.size());
  svg << "<g fill=\"" << kVertexColor << "\">\n";
  for (const Point& point : points) {
    writeCircle(svg, viewport, point, radius);
  }
  svg << "</g>\n";
  if (!tour.empty()) {
    svg << "<g fill=\"" << kStartColor << "\">\n";
    writeCircle(svg, viewport, points[tour.order().front()], radius * 1.8);
    svg << "</g>\n";
  }
  svg << "</svg>\n";
  out << svg.str();
}

}  // namespace tsp
