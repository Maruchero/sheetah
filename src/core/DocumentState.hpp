// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "core/Geometry.hpp"

namespace sheetah::core {

/// Tracks loaded document page sizes (in PDF points) and current 0-based page index.
class DocumentState {
 public:
  void setPages(std::vector<PageSizePt> pages);
  void clear() noexcept;

  [[nodiscard]] bool hasDocument() const noexcept;
  [[nodiscard]] std::size_t pageCount() const noexcept;
  [[nodiscard]] std::size_t currentPageIndex() const noexcept;
  [[nodiscard]] std::optional<PageSizePt> currentPageSize() const noexcept;

  [[nodiscard]] bool canGoNext() const noexcept;
  [[nodiscard]] bool canGoPrev() const noexcept;

  bool nextPage() noexcept;
  bool prevPage() noexcept;
  bool goToPage(std::size_t pageIndex) noexcept;

 private:
  std::vector<PageSizePt> pages_;
  std::size_t currentPage_ = 0;
};

}  // namespace sheetah::core
