// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/DocumentState.hpp"

#include <utility>

namespace sheetah::core {

void DocumentState::setPages(std::vector<PageSizePt> pages) {
  pages_ = std::move(pages);
  currentPage_ = 0;
}

void DocumentState::clear() noexcept {
  pages_.clear();
  currentPage_ = 0;
}

bool DocumentState::hasDocument() const noexcept {
  return !pages_.empty();
}

std::size_t DocumentState::pageCount() const noexcept {
  return pages_.size();
}

std::size_t DocumentState::currentPageIndex() const noexcept {
  return currentPage_;
}

std::optional<PageSizePt> DocumentState::currentPageSize() const noexcept {
  if (pages_.empty()) {
    return std::nullopt;
  }
  return pages_[currentPage_];
}

bool DocumentState::canGoNext() const noexcept {
  return !pages_.empty() && currentPage_ + 1 < pages_.size();
}

bool DocumentState::canGoPrev() const noexcept {
  return !pages_.empty() && currentPage_ > 0;
}

bool DocumentState::nextPage() noexcept {
  if (!canGoNext()) {
    return false;
  }
  ++currentPage_;
  return true;
}

bool DocumentState::prevPage() noexcept {
  if (!canGoPrev()) {
    return false;
  }
  --currentPage_;
  return true;
}

bool DocumentState::goToPage(std::size_t pageIndex) noexcept {
  if (pageIndex >= pages_.size() || pageIndex == currentPage_) {
    return false;
  }
  currentPage_ = pageIndex;
  return true;
}

}  // namespace sheetah::core
