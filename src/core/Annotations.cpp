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

std::optional<PointPt> computeFocusPoint(const auto& records) noexcept {
  bool hasPoint = false;
  double minX = 0.0;
  double maxX = 0.0;
  double minY = 0.0;
  double maxY = 0.0;

  for (const auto& rec : records) {
    for (const PointPt& pt : rec.stroke.points) {
      if (!hasPoint) {
        minX = maxX = pt.x;
        minY = maxY = pt.y;
        hasPoint = true;
      } else {
        minX = std::min(minX, pt.x);
        maxX = std::max(maxX, pt.x);
        minY = std::min(minY, pt.y);
        maxY = std::max(maxY, pt.y);
      }
    }
  }

  if (!hasPoint) {
    return std::nullopt;
  }
  return PointPt{
      .x = 0.5 * (minX + maxX),
      .y = 0.5 * (minY + maxY),
  };
}

}  // namespace

void DocumentAnnotations::addStroke(std::size_t pageIndex, Stroke stroke) {
  if (stroke.points.empty()) {
    return;
  }
  if (inEraseBatch_) {
    endEraseBatch();
  }

  auto& strokes = pageStrokes_[pageIndex];
  const std::size_t index = strokes.size();
  strokes.push_back(stroke);

  HistoryEntry entry;
  entry.type = HistoryEntry::Type::Add;
  entry.pageIndex = pageIndex;
  entry.records.push_back(StrokeRecord{
      .index = index,
      .stroke = std::move(stroke),
  });
  undoStack_.push_back(std::move(entry));
  redoStack_.clear();
}

void DocumentAnnotations::beginEraseBatch() {
  if (inEraseBatch_) {
    endEraseBatch();
  }
  inEraseBatch_ = true;
  pendingErase_.reset();
}

void DocumentAnnotations::endEraseBatch() {
  if (!inEraseBatch_) {
    return;
  }
  inEraseBatch_ = false;
  if (pendingErase_ && !pendingErase_->records.empty()) {
    undoStack_.push_back(std::move(*pendingErase_));
    redoStack_.clear();
  }
  pendingErase_.reset();
}

bool DocumentAnnotations::eraseStrokesNear(std::size_t pageIndex,
                                           PointPt point,
                                           double radiusPt) {
  const auto it = pageStrokes_.find(pageIndex);
  if (it == pageStrokes_.end() || radiusPt < 0.0) {
    return false;
  }

  auto& strokes = it->second;
  std::vector<StrokeRecord> removed;

  for (std::size_t i = 0; i < strokes.size();) {
    if (strokeIntersectsCircle(strokes[i], point, radiusPt)) {
      removed.push_back(StrokeRecord{
          .index = i,
          .stroke = std::move(strokes[i]),
      });
      strokes.erase(strokes.begin() + static_cast<std::ptrdiff_t>(i));
    } else {
      ++i;
    }
  }

  if (strokes.empty()) {
    pageStrokes_.erase(it);
  }

  if (removed.empty()) {
    return false;
  }

  if (inEraseBatch_) {
    if (!pendingErase_ || pendingErase_->pageIndex != pageIndex) {
      if (pendingErase_ && !pendingErase_->records.empty()) {
        undoStack_.push_back(std::move(*pendingErase_));
        redoStack_.clear();
      }
      pendingErase_ = HistoryEntry{
          .type = HistoryEntry::Type::Erase,
          .pageIndex = pageIndex,
          .records = {},
      };
    }
    for (auto& rec : removed) {
      pendingErase_->records.push_back(std::move(rec));
    }
  } else {
    undoStack_.push_back(HistoryEntry{
        .type = HistoryEntry::Type::Erase,
        .pageIndex = pageIndex,
        .records = std::move(removed),
    });
    redoStack_.clear();
  }
  return true;
}

bool DocumentAnnotations::canUndo() const noexcept {
  return !undoStack_.empty();
}

bool DocumentAnnotations::canRedo() const noexcept {
  return !redoStack_.empty();
}

std::optional<HistoryChange> DocumentAnnotations::undo() {
  if (inEraseBatch_) {
    endEraseBatch();
  }
  if (undoStack_.empty()) {
    return std::nullopt;
  }

  HistoryEntry entry = std::move(undoStack_.back());
  undoStack_.pop_back();

  auto& strokes = pageStrokes_[entry.pageIndex];
  if (entry.type == HistoryEntry::Type::Add) {
    for (auto it = entry.records.rbegin(); it != entry.records.rend(); ++it) {
      if (it->index < strokes.size()) {
        strokes.erase(strokes.begin() + static_cast<std::ptrdiff_t>(it->index));
      }
    }
  } else {
    for (auto it = entry.records.rbegin(); it != entry.records.rend(); ++it) {
      const std::size_t insertPos = std::min(it->index, strokes.size());
      strokes.insert(strokes.begin() + static_cast<std::ptrdiff_t>(insertPos),
                     it->stroke);
    }
  }

  if (strokes.empty()) {
    pageStrokes_.erase(entry.pageIndex);
  }

  const HistoryChange change{
      .pageIndex = entry.pageIndex,
      .focusPoint = computeFocusPoint(entry.records),
  };
  redoStack_.push_back(std::move(entry));
  return change;
}

std::optional<HistoryChange> DocumentAnnotations::redo() {
  if (inEraseBatch_) {
    endEraseBatch();
  }
  if (redoStack_.empty()) {
    return std::nullopt;
  }

  HistoryEntry entry = std::move(redoStack_.back());
  redoStack_.pop_back();

  auto& strokes = pageStrokes_[entry.pageIndex];
  if (entry.type == HistoryEntry::Type::Add) {
    for (const auto& rec : entry.records) {
      const std::size_t insertPos = std::min(rec.index, strokes.size());
      strokes.insert(strokes.begin() + static_cast<std::ptrdiff_t>(insertPos),
                     rec.stroke);
    }
  } else {
    for (const auto& rec : entry.records) {
      if (rec.index < strokes.size()) {
        strokes.erase(strokes.begin() + static_cast<std::ptrdiff_t>(rec.index));
      }
    }
  }

  if (strokes.empty()) {
    pageStrokes_.erase(entry.pageIndex);
  }

  const HistoryChange change{
      .pageIndex = entry.pageIndex,
      .focusPoint = computeFocusPoint(entry.records),
  };
  undoStack_.push_back(std::move(entry));
  return change;
}

void DocumentAnnotations::clear() noexcept {
  pageStrokes_.clear();
  undoStack_.clear();
  redoStack_.clear();
  inEraseBatch_ = false;
  pendingErase_.reset();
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
