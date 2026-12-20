// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/Annotations.hpp"

#include <utility>

namespace sheetah::core {

void DocumentAnnotations::addStroke(std::size_t pageIndex, Stroke stroke) {
  if (stroke.points.empty()) {
    return;
  }
  pageStrokes_[pageIndex].push_back(std::move(stroke));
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
