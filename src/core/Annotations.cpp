// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/Annotations.hpp"

#include <algorithm>
#include <utility>

namespace sheetah::core {

namespace {

double pointToSegmentDistSq(PointPt p, PointPt a, PointPt b) noexcept {
  const double abx = b.x - a.x;
  const double aby = b.y - a.y;
  const double abLenSq = abx * abx + aby * aby;
  if (abLenSq <= 0.0) {
    const double dx = p.x - a.x;
    const double dy = p.y - a.y;
    return dx * dx + dy * dy;
  }

  const double t =
      std::clamp(((p.x - a.x) * abx + (p.y - a.y) * aby) / abLenSq, 0.0, 1.0);
  const double projX = a.x + t * abx;
  const double projY = a.y + t * aby;
  const double dx = p.x - projX;
  const double dy = p.y - projY;
  return dx * dx + dy * dy;
}

bool strokeIntersectsCircle(const Stroke& stroke,
                            PointPt center,
                            double radiusPt) noexcept {
  const auto& pts = stroke.points;
  if (pts.empty()) {
    return false;
  }

  const double hitRadius = radiusPt + 0.5 * stroke.style.widthPt;
  const double hitRadiusSq = hitRadius * hitRadius;

  if (pts.size() == 1) {
    return pointToSegmentDistSq(center, pts[0], pts[0]) <= hitRadiusSq;
  }

  for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
    if (pointToSegmentDistSq(center, pts[i], pts[i + 1]) <= hitRadiusSq) {
      return true;
    }
  }
  return false;
}

}  // namespace

void DocumentAnnotations::addStroke(std::size_t pageIndex, Stroke stroke) {
  if (stroke.points.empty()) {
    return;
  }
  pageStrokes_[pageIndex].push_back(std::move(stroke));
}

bool DocumentAnnotations::eraseStrokesNear(std::size_t pageIndex,
                                           PointPt point,
                                           double radiusPt) {
  const auto it = pageStrokes_.find(pageIndex);
  if (it == pageStrokes_.end() || radiusPt < 0.0) {
    return false;
  }

  auto& strokes = it->second;
  const std::size_t erased = std::erase_if(
      strokes, [&](const Stroke& stroke) {
        return strokeIntersectsCircle(stroke, point, radiusPt);
      });

  if (strokes.empty()) {
    pageStrokes_.erase(it);
  }
  return erased > 0;
}

void DocumentAnnotations::clear() noexcept {
  pageStrokes_.clear();
}

const std::vector<Stroke>& DocumentAnnotations::strokesForPage(
    std::size_t pageIndex) const noexcept {
  static const std::vector<Stroke> kEmpty;
  const auto it = pageStrokes_.find(pageIndex);
  if (it == pageStrokes_.end()) {
    return kEmpty;
  }
  return it->second;
}

}  // namespace sheetah::core
