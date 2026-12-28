// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <unordered_map>
#include <vector>

#include "core/Geometry.hpp"

namespace sheetah::core {

/// Visual appearance of a freehand annotation stroke (width in PDF points).
struct StrokeStyle {
  double red = 0.80;
  double green = 0.12;
  double blue = 0.12;
  double alpha = 0.90;
  double widthPt = 2.0;
};

/// A single freehand stroke stored in PDF point coordinates.
struct Stroke {
  StrokeStyle style;
  std::vector<PointPt> points;
};

/// Stores freehand annotation strokes per 0-based page index.
class DocumentAnnotations {
 public:
  void addStroke(std::size_t pageIndex, Stroke stroke);
  bool eraseStrokesNear(std::size_t pageIndex, PointPt point, double radiusPt);
  void clear() noexcept;

  [[nodiscard]] const std::vector<Stroke>& strokesForPage(
      std::size_t pageIndex) const noexcept;

 private:
  std::unordered_map<std::size_t, std::vector<Stroke>> pageStrokes_;
};

}  // namespace sheetah::core
