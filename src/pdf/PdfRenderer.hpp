// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cairo.h>
#include <glibmm/dispatcher.h>

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

#include "core/Geometry.hpp"

namespace sheetah::pdf {

/// Page sizing mode relative to the visible viewer viewport.
enum class ZoomMode {
  FitPage,
  FitWidth,
  Custom,
};

/// Computes the logical display scale (logical px per PDF point) for a page.
[[nodiscard]] double computePageDisplayScale(core::PageSizePt pageSize,
                                             int availWidth,
                                             int availHeight,
                                             ZoomMode zoomMode,
                                             double zoomFactor) noexcept;

/// Converts zoomFactor (1.0 = Fit-to-Page) to an exact integer comparison key.
[[nodiscard]] int zoomFactorToKey(double zoomFactor) noexcept;

/// Immutable Cairo image surface rendered for a single PDF page.
struct CachedPage {
  std::shared_ptr<cairo_surface_t> surface;
  std::uint64_t generation = 0;
  int availWidth = 0;
  int availHeight = 0;
  ZoomMode zoomMode = ZoomMode::FitPage;
  int zoomKey = 1000;
  int scaleFactor = 1;
  double logicalWidth = 0.0;
  double logicalHeight = 0.0;
  bool failed = false;

  [[nodiscard]] bool matches(std::uint64_t gen,
                             int width,
                             int height,
                             ZoomMode mode,
                             int zKey,
                             int scale) const noexcept {
    return generation == gen && availWidth == width && availHeight == height &&
           zoomMode == mode && zoomKey == zKey && scaleFactor == scale;
  }
};

/// Asynchronous Poppler PDF loader and adjacent-page pre-caching worker.
class PdfRenderer {
 public:
  using OpenCallback =
      std::function<void(bool ok, std::vector<core::PageSizePt> pageSizes)>;
  using RenderCallback = std::function<void()>;

  PdfRenderer();
  ~PdfRenderer();

  PdfRenderer(const PdfRenderer&) = delete;
  PdfRenderer& operator=(const PdfRenderer&) = delete;
  PdfRenderer(PdfRenderer&&) = delete;
  PdfRenderer& operator=(PdfRenderer&&) = delete;

  void setCallbacks(OpenCallback onOpen, RenderCallback onRender);

  /// Opens a PDF asynchronously on the worker thread. Must be called on UI thread.
  void openDocument(const std::filesystem::path& path);

  /// Closes the current PDF and clears cached surfaces. Must be called on UI thread.
  void closeDocument();

  /// Requests rendering for currentPage and pre-caching of adjacent pages.
  void requestRender(std::size_t currentPage,
                     int availWidth,
                     int availHeight,
                     ZoomMode zoomMode,
                     double zoomFactor,
                     int scaleFactor);

  /// Returns the cached surface for pageIndex if available.
  [[nodiscard]] std::optional<CachedPage> cachedPage(
      std::size_t pageIndex) const;

 private:
  struct OpenResult {
    std::uint64_t generation = 0;
    bool ok = false;
    std::vector<core::PageSizePt> pageSizes;
  };

  void workerLoop();
  void onDispatcher();
  void evictDistantCacheEntriesLocked(std::size_t centerPage);
  [[nodiscard]] std::optional<std::size_t> pickNextPageLocked(
      std::size_t currentPage,
      std::size_t pageCount,
      std::uint64_t gen,
      int availW,
      int availH,
      ZoomMode zoomMode,
      int zoomKey,
      int scaleFactor) const;

  OpenCallback onOpen_;
  RenderCallback onRender_;
  std::uint64_t uiGeneration_ = 0;

  // Lock ordering: always acquire mutex_ before cacheMutex_ if both are needed.
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  bool stop_ = false;
  std::uint64_t generation_ = 0;
  bool hasPendingClose_ = false;
  bool hasPendingOpen_ = false;
  std::filesystem::path pendingOpenPath_;
  std::uint64_t pendingOpenGeneration_ = 0;

  bool hasDesiredViewport_ = false;
  std::size_t desiredPage_ = 0;
  int desiredAvailW_ = 0;
  int desiredAvailH_ = 0;
  ZoomMode desiredZoomMode_ = ZoomMode::FitPage;
  double desiredZoomFactor_ = 1.0;
  int desiredZoomKey_ = 1000;
  int desiredScaleFactor_ = 1;

  mutable std::mutex cacheMutex_;
  std::unordered_map<std::size_t, CachedPage> cache_;

  std::mutex resultsMutex_;
  std::optional<OpenResult> latestOpenResult_;
  bool renderUpdated_ = false;

  // Declared before worker_ so dispatcher_ outlives the worker thread.
  Glib::Dispatcher dispatcher_;
  std::thread worker_;
};

}  // namespace sheetah::pdf
