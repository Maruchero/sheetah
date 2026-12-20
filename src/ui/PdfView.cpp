// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/PdfView.hpp"

#include <cairo.h>

#include <algorithm>
#include <cmath>

namespace sheetah::ui {

PdfView::PdfView(const core::DocumentState& documentState,
                 pdf::PdfRenderer& renderer)
    : documentState_(documentState), renderer_(renderer) {
  set_hexpand(true);
  set_vexpand(true);
  set_draw_func(sigc::mem_fun(*this, &PdfView::onDraw));
  signal_resize().connect(sigc::mem_fun(*this, &PdfView::onResize));
  property_scale_factor().signal_changed().connect(
      sigc::mem_fun(*this, &PdfView::requestCurrentRender));
}

void PdfView::requestCurrentRender() {
  if (!documentState_.hasDocument()) {
    return;
  }

  const int width = get_width();
  const int height = get_height();
  if (width <= 0 || height <= 0) {
    return;
  }

  const int availW = std::max(1, width - 2 * kPagePaddingPx);
  const int availH = std::max(1, height - 2 * kPagePaddingPx);
  renderer_.requestRender(documentState_.currentPageIndex(), availW, availH,
                          get_scale_factor());
}

void PdfView::onResize(int width, int height) {
  (void)width;
  (void)height;
  requestCurrentRender();
}

void PdfView::onDraw(const Cairo::RefPtr<Cairo::Context>& cr,
                     int width,
                     int height) {
  if (!documentState_.hasDocument() || width <= 0 || height <= 0) {
    return;
  }

  const auto pageSizeOpt = documentState_.currentPageSize();
  if (!pageSizeOpt || !pageSizeOpt->isValid()) {
    return;
  }

  const int availW = std::max(1, width - 2 * kPagePaddingPx);
  const int availH = std::max(1, height - 2 * kPagePaddingPx);
  const double fitScale =
      std::min(static_cast<double>(availW) / pageSizeOpt->width,
               static_cast<double>(availH) / pageSizeOpt->height);
  if (fitScale <= 0.0) {
    return;
  }

  const double drawW = pageSizeOpt->width * fitScale;
  const double drawH = pageSizeOpt->height * fitScale;
  const double drawX = (static_cast<double>(width) - drawW) / 2.0;
  const double drawY = (static_cast<double>(height) - drawH) / 2.0;

  cairo_t* rawCr = cr->cobj();

  cairo_set_source_rgb(rawCr, 1.0, 1.0, 1.0);
  cairo_rectangle(rawCr, drawX, drawY, drawW, drawH);
  cairo_fill(rawCr);

  const std::size_t currentPage = documentState_.currentPageIndex();
  const int scaleFactor = std::max(1, get_scale_factor());
  const auto cached = renderer_.cachedPage(currentPage);

  if (!cached || cached->availWidth != availW || cached->availHeight != availH ||
      cached->scaleFactor != scaleFactor) {
    renderer_.requestRender(currentPage, availW, availH, scaleFactor);
  }

  if (cached && cached->surface && cached->logicalWidth > 0.0 &&
      cached->logicalHeight > 0.0) {
    cairo_save(rawCr);
    cairo_translate(rawCr, drawX, drawY);
    if (std::abs(cached->logicalWidth - drawW) > 0.5 ||
        std::abs(cached->logicalHeight - drawH) > 0.5) {
      cairo_scale(rawCr, drawW / cached->logicalWidth,
                  drawH / cached->logicalHeight);
    }
    cairo_set_source_surface(rawCr, cached->surface.get(), 0.0, 0.0);
    cairo_paint(rawCr);
    cairo_restore(rawCr);
  }

  cairo_set_source_rgba(rawCr, 0.0, 0.0, 0.0, 0.18);
  cairo_set_line_width(rawCr, 1.0);
  cairo_rectangle(rawCr, drawX + 0.5, drawY + 0.5,
                  std::max(0.0, drawW - 1.0), std::max(0.0, drawH - 1.0));
  cairo_stroke(rawCr);
}

}  // namespace sheetah::ui
