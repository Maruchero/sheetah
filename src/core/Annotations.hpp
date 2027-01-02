// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <optional>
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

/// Result of an undo or redo operation, including the affected area center.
struct HistoryChange {
  std::size_t pageIndex = 0;
  std::optional<PointPt> focusPoint;
};

/// Stores freehand annotation strokes per 0-based page index with undo/redo history.
class DocumentAnnotations {
 public:
  void addStroke(std::size_t pageIndex, Stroke stroke);

  /// Groups multiple erase calls (e.g., one drag gesture) into a single undo step.
  void beginEraseBatch();
  void endEraseBatch();
  bool eraseStrokesNear(std::size_t pageIndex, PointPt point, double radiusPt);

  [[nodiscard]] bool canUndo() const noexcept;
  [[nodiscard]] bool canRedo() const noexcept;
  std::optional<HistoryChange> undo();
  std::optional<HistoryChange> redo();

  void clear() noexcept;

  [[nodiscard]] const std::vector<Stroke>& strokesForPage(
      std::size_t pageIndex) const noexcept;

 private:
  struct StrokeRecord {
    std::size_t index = 0;
    Stroke stroke;
  };

  struct HistoryEntry {
    enum class Type {
      Add,
      Erase,
    };

    Type type = Type::Add;
    std::size_t pageIndex = 0;
    std::vector<StrokeRecord> records;
  };

  std::unordered_map<std::size_t, std::vector<Stroke>> pageStrokes_;
  std::vector<HistoryEntry> undoStack_;
  std::vector<HistoryEntry> redoStack_;
  bool inEraseBatch_ = false;
  std::optional<HistoryEntry> pendingErase_;
};

}  // namespace sheetah::core
