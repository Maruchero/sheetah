// SPDX-License-Identifier: GPL-3.0-or-later

#include "pdf/PdfRenderer.hpp"

#include <gio/gio.h>
#include <poppler.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace sheetah::pdf {

double computePageDisplayScale(core::PageSizePt pageSize,
                               int availWidth,
                               int availHeight,
                               ZoomMode zoomMode,
                               double zoomFactor) noexcept {
  if (!pageSize.isValid() || availWidth <= 0 || availHeight <= 0) {
    return 0.0;
  }

  const double widthScale = static_cast<double>(availWidth) / pageSize.width;
  const double heightScale = static_cast<double>(availHeight) / pageSize.height;
  const double fitPageScale = std::min(widthScale, heightScale);

  switch (zoomMode) {
    case ZoomMode::FitPage:
      return fitPageScale;
    case ZoomMode::FitWidth:
      return widthScale;
    case ZoomMode::Custom:
      return fitPageScale * std::max(0.1, zoomFactor);
  }
  return fitPageScale;
}

int zoomFactorToKey(double zoomFactor) noexcept {
  return static_cast<int>(std::lround(zoomFactor * 1000.0));
}

namespace {

constexpr int kMaxSurfaceDimPx = 8192;

std::shared_ptr<cairo_surface_t> renderPopplerPage(PopplerDocument* doc,
                                                   std::size_t pageIndex,
                                                   core::PageSizePt pageSize,
                                                   int availW,
                                                   int availH,
                                                   ZoomMode zoomMode,
                                                   double zoomFactor,
                                                   int scaleFactor,
                                                   double& outLogicalW,
                                                   double& outLogicalH) {
  const double displayScale = computePageDisplayScale(
      pageSize, availW, availH, zoomMode, zoomFactor);
  if (doc == nullptr || displayScale <= 0.0) {
    return nullptr;
  }

  outLogicalW = pageSize.width * displayScale;
  outLogicalH = pageSize.height * displayScale;

  double bufferScale = static_cast<double>(scaleFactor);
  const double maxRawDim =
      std::max(outLogicalW * bufferScale, outLogicalH * bufferScale);
  if (maxRawDim > static_cast<double>(kMaxSurfaceDimPx)) {
    bufferScale *= static_cast<double>(kMaxSurfaceDimPx) / maxRawDim;
  }

  const int pixelW =
      std::max(1, static_cast<int>(std::lround(outLogicalW * bufferScale)));
  const int pixelH =
      std::max(1, static_cast<int>(std::lround(outLogicalH * bufferScale)));

  PopplerPage* page =
      poppler_document_get_page(doc, static_cast<int>(pageIndex));
  if (page == nullptr) {
    return nullptr;
  }

  cairo_surface_t* rawSurface =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pixelW, pixelH);
  if (cairo_surface_status(rawSurface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(rawSurface);
    g_object_unref(page);
    return nullptr;
  }

  cairo_surface_set_device_scale(
      rawSurface, static_cast<double>(pixelW) / outLogicalW,
      static_cast<double>(pixelH) / outLogicalH);

  cairo_t* cr = cairo_create(rawSurface);
  cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
  cairo_paint(cr);
  cairo_scale(cr, displayScale, displayScale);
  poppler_page_render(page, cr);
  cairo_destroy(cr);
  cairo_surface_flush(rawSurface);

  g_object_unref(page);
  return std::shared_ptr<cairo_surface_t>(rawSurface, cairo_surface_destroy);
}

}  // namespace

PdfRenderer::PdfRenderer() {
  dispatcher_.connect(sigc::mem_fun(*this, &PdfRenderer::onDispatcher));
  worker_ = std::thread(&PdfRenderer::workerLoop, this);
}

PdfRenderer::~PdfRenderer() {
  {
    std::lock_guard lock(mutex_);
    stop_ = true;
  }
  cv_.notify_all();
  if (worker_.joinable()) {
    worker_.join();
  }
}

void PdfRenderer::setCallbacks(OpenCallback onOpen, RenderCallback onRender) {
  onOpen_ = std::move(onOpen);
  onRender_ = std::move(onRender);
}

void PdfRenderer::openDocument(const std::filesystem::path& path) {
  {
    std::lock_guard lock(mutex_);
    ++generation_;
    uiGeneration_ = generation_;
    pendingOpenPath_ = path;
    pendingOpenGeneration_ = generation_;
    hasPendingOpen_ = true;
    hasPendingClose_ = false;
    hasDesiredViewport_ = false;
    desiredPage_ = 0;

    std::lock_guard cacheLock(cacheMutex_);
    cache_.clear();
  }
  cv_.notify_one();
}

void PdfRenderer::closeDocument() {
  {
    std::lock_guard lock(mutex_);
    ++generation_;
    uiGeneration_ = generation_;
    hasPendingClose_ = true;
    hasPendingOpen_ = false;
    pendingOpenPath_.clear();
    hasDesiredViewport_ = false;
    desiredPage_ = 0;

    std::lock_guard cacheLock(cacheMutex_);
    cache_.clear();
  }
  cv_.notify_one();
}

void PdfRenderer::requestRender(std::size_t currentPage,
                                int availWidth,
                                int availHeight,
                                ZoomMode zoomMode,
                                double zoomFactor,
                                int scaleFactor) {
  if (availWidth <= 0 || availHeight <= 0) {
    return;
  }

  const int clampedScale = std::max(1, scaleFactor);
  const int zoomKey = zoomFactorToKey(zoomFactor);
  bool shouldNotify = false;
  {
    std::lock_guard lock(mutex_);
    const bool changed =
        !hasDesiredViewport_ || desiredPage_ != currentPage ||
        desiredAvailW_ != availWidth || desiredAvailH_ != availHeight ||
        desiredZoomMode_ != zoomMode || desiredZoomKey_ != zoomKey ||
        desiredScaleFactor_ != clampedScale;

    desiredPage_ = currentPage;
    desiredAvailW_ = availWidth;
    desiredAvailH_ = availHeight;
    desiredZoomMode_ = zoomMode;
    desiredZoomFactor_ = zoomFactor;
    desiredZoomKey_ = zoomKey;
    desiredScaleFactor_ = clampedScale;
    hasDesiredViewport_ = true;

    std::lock_guard cacheLock(cacheMutex_);
    evictDistantCacheEntriesLocked(currentPage);

    const auto it = cache_.find(currentPage);
    const bool currentMissing =
        it == cache_.end() ||
        !it->second.matches(generation_, availWidth, availHeight, zoomMode,
                            zoomKey, clampedScale);
    shouldNotify = changed || currentMissing;
  }

  if (shouldNotify) {
    cv_.notify_one();
  }
}

std::optional<CachedPage> PdfRenderer::cachedPage(std::size_t pageIndex) const {
  std::lock_guard cacheLock(cacheMutex_);
  const auto it = cache_.find(pageIndex);
  if (it == cache_.end() || it->second.failed) {
    return std::nullopt;
  }
  return it->second;
}

void PdfRenderer::evictDistantCacheEntriesLocked(std::size_t centerPage) {
  for (auto it = cache_.begin(); it != cache_.end();) {
    const std::size_t idx = it->first;
    const std::size_t dist =
        idx > centerPage ? idx - centerPage : centerPage - idx;
    if (dist > 2) {
      it = cache_.erase(it);
    } else {
      ++it;
    }
  }
}

std::optional<std::size_t> PdfRenderer::pickNextPageLocked(
    std::size_t currentPage,
    std::size_t pageCount,
    std::uint64_t gen,
    int availW,
    int availH,
    ZoomMode zoomMode,
    int zoomKey,
    int scaleFactor) const {
  if (pageCount == 0 || currentPage >= pageCount) {
    return std::nullopt;
  }

  const auto needsRender = [&](std::size_t pageIndex) {
    const auto it = cache_.find(pageIndex);
    return it == cache_.end() ||
           !it->second.matches(gen, availW, availH, zoomMode, zoomKey,
                               scaleFactor);
  };

  if (needsRender(currentPage)) {
    return currentPage;
  }
  if (currentPage + 1 < pageCount && needsRender(currentPage + 1)) {
    return currentPage + 1;
  }
  if (currentPage > 0 && needsRender(currentPage - 1)) {
    return currentPage - 1;
  }
  return std::nullopt;
}

void PdfRenderer::onDispatcher() {
  std::optional<OpenResult> openResult;
  bool renderUpdated = false;
  {
    std::lock_guard lock(resultsMutex_);
    openResult = std::move(latestOpenResult_);
    latestOpenResult_.reset();
    renderUpdated = renderUpdated_;
    renderUpdated_ = false;
  }

  if (openResult && openResult->generation == uiGeneration_ && onOpen_) {
    onOpen_(openResult->ok, std::move(openResult->pageSizes));
  }

  if (renderUpdated && onRender_) {
    onRender_();
  }
}

void PdfRenderer::workerLoop() {
  PopplerDocument* doc = nullptr;
  std::uint64_t docGen = 0;
  std::vector<core::PageSizePt> pageSizes;

  while (true) {
    bool doClose = false;
    bool doOpen = false;
    std::filesystem::path openPath;
    std::uint64_t openGen = 0;

    bool doRender = false;
    std::size_t targetPage = 0;
    std::uint64_t targetGen = 0;
    int availW = 0;
    int availH = 0;
    ZoomMode zoomMode = ZoomMode::FitPage;
    double zoomFactor = 1.0;
    int zoomKey = 1000;
    int scaleFactor = 1;

    {
      std::unique_lock lock(mutex_);
      cv_.wait(lock, [&]() {
        if (stop_ || hasPendingClose_ || hasPendingOpen_) {
          return true;
        }
        if (!hasDesiredViewport_ || doc == nullptr || docGen != generation_ ||
            pageSizes.empty()) {
          return false;
        }
        std::lock_guard cacheLock(cacheMutex_);
        return pickNextPageLocked(desiredPage_, pageSizes.size(), generation_,
                                  desiredAvailW_, desiredAvailH_,
                                  desiredZoomMode_, desiredZoomKey_,
                                  desiredScaleFactor_)
            .has_value();
      });

      if (stop_) {
        break;
      }

      if (hasPendingClose_) {
        hasPendingClose_ = false;
        doClose = true;
      } else if (hasPendingOpen_) {
        hasPendingOpen_ = false;
        doOpen = true;
        openPath = pendingOpenPath_;
        openGen = pendingOpenGeneration_;
      } else {
        std::lock_guard cacheLock(cacheMutex_);
        if (const auto next = pickNextPageLocked(
                desiredPage_, pageSizes.size(), generation_, desiredAvailW_,
                desiredAvailH_, desiredZoomMode_, desiredZoomKey_,
                desiredScaleFactor_)) {
          doRender = true;
          targetPage = *next;
          targetGen = generation_;
          availW = desiredAvailW_;
          availH = desiredAvailH_;
          zoomMode = desiredZoomMode_;
          zoomFactor = desiredZoomFactor_;
          zoomKey = desiredZoomKey_;
          scaleFactor = desiredScaleFactor_;
        }
      }
    }

    if (doClose) {
      if (doc != nullptr) {
        g_object_unref(doc);
        doc = nullptr;
      }
      docGen = 0;
      pageSizes.clear();
      continue;
    }

    if (doOpen) {
      if (doc != nullptr) {
        g_object_unref(doc);
        doc = nullptr;
      }
      docGen = openGen;
      pageSizes.clear();

      GFile* file = g_file_new_for_path(openPath.c_str());
      if (file != nullptr) {
        GError* error = nullptr;
        doc = poppler_document_new_from_gfile(file, nullptr, nullptr, &error);
        g_object_unref(file);
        if (error != nullptr) {
          g_error_free(error);
        }
      }

      bool ok = false;
      if (doc != nullptr) {
        const int count = poppler_document_get_n_pages(doc);
        if (count > 0) {
          pageSizes.reserve(static_cast<std::size_t>(count));
          for (int i = 0; i < count; ++i) {
            PopplerPage* page = poppler_document_get_page(doc, i);
            double w = 0.0;
            double h = 0.0;
            if (page != nullptr) {
              poppler_page_get_size(page, &w, &h);
              g_object_unref(page);
            }
            pageSizes.push_back(core::PageSizePt{w, h});
          }
          ok = true;
        }
      }

      {
        std::lock_guard lock(resultsMutex_);
        latestOpenResult_ = OpenResult{
            .generation = openGen,
            .ok = ok,
            .pageSizes = pageSizes,
        };
      }
      dispatcher_.emit();
      continue;
    }

    if (doRender && doc != nullptr) {
      const core::PageSizePt pageSize = pageSizes[targetPage];
      double logicalW = 0.0;
      double logicalH = 0.0;
      auto surface = renderPopplerPage(doc, targetPage, pageSize, availW,
                                       availH, zoomMode, zoomFactor,
                                       scaleFactor, logicalW, logicalH);

      bool published = false;
      {
        std::lock_guard lock(mutex_);
        if (!stop_ && !hasPendingOpen_ && !hasPendingClose_ &&
            generation_ == targetGen) {
          const bool currentMatches =
              desiredAvailW_ == availW && desiredAvailH_ == availH &&
              desiredZoomMode_ == zoomMode && desiredZoomKey_ == zoomKey &&
              desiredScaleFactor_ == scaleFactor;
          const std::size_t dist = targetPage > desiredPage_
                                       ? targetPage - desiredPage_
                                       : desiredPage_ - targetPage;

          if (surface || currentMatches) {
            const bool isFailed = (surface == nullptr);
            std::lock_guard cacheLock(cacheMutex_);
            if (dist <= 2) {
              cache_[targetPage] = CachedPage{
                  .surface = std::move(surface),
                  .generation = targetGen,
                  .availWidth = availW,
                  .availHeight = availH,
                  .zoomMode = zoomMode,
                  .zoomKey = zoomKey,
                  .scaleFactor = scaleFactor,
                  .logicalWidth = logicalW,
                  .logicalHeight = logicalH,
                  .failed = isFailed,
              };
              evictDistantCacheEntriesLocked(desiredPage_);
              published = !isFailed;
            }
          }
        }
      }

      if (published) {
        {
          std::lock_guard lock(resultsMutex_);
          renderUpdated_ = true;
        }
        dispatcher_.emit();
      }
    }
  }

  if (doc != nullptr) {
    g_object_unref(doc);
    doc = nullptr;
  }
}

}  // namespace sheetah::pdf
