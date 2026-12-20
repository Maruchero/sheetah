// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/PdfView.hpp"

#include <cairo.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace sheetah::ui {

namespace {

void drawStroke(cairo_t* cr, const core::Stroke& stroke) {
  const auto& pts = stroke.points;
  if (pts.empty()) {
    return;
  }

  cairo_set_source_rgba(cr, stroke.style.red, stroke.style.green,
                        stroke.style.blue, stroke.style.alpha);
  cairo_set_line_width(cr, stroke.style.widthPt);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

  if (pts.size() == 1) {
    cairo_move_to(cr, pts[0].x, pts[0].y);
    cairo_line_to(cr, pts[0].x, pts[0].y);
    cairo_stroke(cr);
    return;
  }

  if (pts.size() == 2) {
    cairo_move_to(cr, pts[0].x, pts[0].y);
    cairo_line_to(cr, pts[1].x, pts[1].y);
    cairo_stroke(cr);
    return;
  }

  cairo_move_to(cr, pts[0].x, pts[0].y);
  double curX = pts[0].x;
  double curY = pts[0].y;

  // Smooth freehand polyline with quadratic Beziers through segment midpoints,
  // converted exactly to Cairo cubic Beziers.
  for (std::size_t i = 1; i + 1 < pts.size(); ++i) {
    const double midX = 0.5 * (pts[i].x + pts[i + 1].x);
    const double midY = 0.5 * (pts[i].y + pts[i + 1].y);

    const double cp1x = curX + (2.0 / 3.0) * (pts[i].x - curX);
    const double cp1y = curY + (2.0 / 3.0) * (pts[i].y - curY);
    const double cp2x = midX + (2.0 / 3.0) * (pts[i].x - midX);
    const double cp2y = midY + (2.0 / 3.0) * (pts[i].y - midY);

    cairo_curve_to(cr, cp1x, cp1y, cp2x, cp2y, midX, midY);
    curX = midX;
    curY = midY;
  }

  cairo_line_to(cr, pts.back().x, pts.back().y);
  cairo_stroke(cr);
}

}  // namespace

PdfView::PdfView(const core::DocumentState& documentState,
                 core::DocumentAnnotations& annotations,
                 pdf::PdfRenderer& renderer)
    : documentState_(documentState),
      annotations_(annotations),
      renderer_(renderer) {
  set_hexpand(true);
  set_vexpand(true);
  set_cursor("crosshair");
  set_draw_func(sigc::mem_fun(*this, &PdfView::onDraw));
  signal_resize().connect(sigc::mem_fun(*this, &PdfView::onResize));
  property_scale_factor().signal_changed().connect(
      sigc::mem_fun(*this, &PdfView::requestCurrentRender));

  auto dragGesture = Gtk::GestureDrag::create();
  dragGesture->set_button(1);  // Left mouse button only for v0.1 freehand ink.
  dragGesture->signal_drag_begin().connect(
      sigc::mem_fun(*this, &PdfView::onDragBegin));
  dragGesture->signal_drag_update().connect(
      sigc::mem_fun(*this, &PdfView::onDragUpdate));
  dragGesture->signal_drag_end().connect(
      sigc::mem_fun(*this, &PdfView::onDragEnd));
  dragGesture->signal_cancel().connect(
      sigc::mem_fun(*this, &PdfView::onDragCancel));
  add_controller(dragGesture);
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

void PdfView::finishActiveStroke() {
  if (!isDrawing_) {
    return;
  }
  isDrawing_ = false;
  if (!activeStroke_.points.empty()) {
    annotations_.addStroke(activePageIndex_, std::move(activeStroke_));
  }
  activeStroke_.points.clear();
  queue_draw();
}

void PdfView::cancelActiveStroke() {
  if (!isDrawing_) {
    return;
  }
  isDrawing_ = false;
  activeStroke_.points.clear();
  queue_draw();
}

std::optional<PdfView::PageRect> PdfView::computePageRect(int width,
                                                          int height) const {
  if (!documentState_.hasDocument() || width <= 0 || height <= 0) {
    return std::nullopt;
  }

  const auto pageSizeOpt = documentState_.currentPageSize();
  if (!pageSizeOpt || !pageSizeOpt->isValid()) {
    return std::nullopt;
  }

  const int availW = std::max(1, width - 2 * kPagePaddingPx);
  const int availH = std::max(1, height - 2 * kPagePaddingPx);
  const double fitScale =
      std::min(static_cast<double>(availW) / pageSizeOpt->width,
               static_cast<double>(availH) / pageSizeOpt->height);
  if (fitScale <= 0.0) {
    return std::nullopt;
  }

  const double drawW = pageSizeOpt->width * fitScale;
  const double drawH = pageSizeOpt->height * fitScale;
  const double drawX = (static_cast<double>(width) - drawW) / 2.0;
  const double drawY = (static_cast<double>(height) - drawH) / 2.0;

  return PageRect{
      .drawX = drawX,
      .drawY = drawY,
      .drawW = drawW,
      .drawH = drawH,
      .fitScale = fitScale,
      .availW = availW,
      .availH = availH,
      .pageSize = *pageSizeOpt,
  };
}

core::PointPt PdfView::widgetToPagePoint(double widgetX,
                                         double widgetY,
                                         const PageRect& rect) const {
  const double rawX = (widgetX - rect.drawX) / rect.fitScale;
  const double rawY = (widgetY - rect.drawY) / rect.fitScale;
  return core::PointPt{
      .x = std::clamp(rawX, 0.0, rect.pageSize.width),
      .y = std::clamp(rawY, 0.0, rect.pageSize.height),
  };
}

void PdfView::onResize(int width, int height) {
  (void)width;
  (void)height;
  requestCurrentRender();
}

void PdfView::onDraw(const Cairo::RefPtr<Cairo::Context>& cr,
                     int width,
                     int height) {
  const auto rectOpt = computePageRect(width, height);
  if (!rectOpt) {
    return;
  }
  const PageRect& rect = *rectOpt;

  cairo_t* rawCr = cr->cobj();

  // Layer 1: Cached PDF page surface (never re-rasterized during drawing).
  cairo_set_source_rgb(rawCr, 1.0, 1.0, 1.0);
  cairo_rectangle(rawCr, rect.drawX, rect.drawY, rect.drawW, rect.drawH);
  cairo_fill(rawCr);

  const std::size_t currentPage = documentState_.currentPageIndex();
  const int scaleFactor = std::max(1, get_scale_factor());
  const auto cached = renderer_.cachedPage(currentPage);

  if (!cached || cached->availWidth != rect.availW ||
      cached->availHeight != rect.availH ||
      cached->scaleFactor != scaleFactor) {
    renderer_.requestRender(currentPage, rect.availW, rect.availH, scaleFactor);
  }

  if (cached && cached->surface && cached->logicalWidth > 0.0 &&
      cached->logicalHeight > 0.0) {
    cairo_save(rawCr);
    cairo_translate(rawCr, rect.drawX, rect.drawY);
    if (std::abs(cached->logicalWidth - rect.drawW) > 0.5 ||
        std::abs(cached->logicalHeight - rect.drawH) > 0.5) {
      cairo_scale(rawCr, rect.drawW / cached->logicalWidth,
                  rect.drawH / cached->logicalHeight);
    }
    cairo_set_source_surface(rawCr, cached->surface.get(), 0.0, 0.0);
    cairo_paint(rawCr);
    cairo_restore(rawCr);
  }

  // Layer 2: Ink overlay drawn in PDF point space, clipped to the page bounds.
  const auto& committedStrokes = annotations_.strokesForPage(currentPage);
  const bool drawActive = isDrawing_ && activePageIndex_ == currentPage &&
                          !activeStroke_.points.empty();
  if (!committedStrokes.empty() || drawActive) {
    cairo_save(rawCr);
    cairo_rectangle(rawCr, rect.drawX, rect.drawY, rect.drawW, rect.drawH);
    cairo_clip(rawCr);
    cairo_translate(rawCr, rect.drawX, rect.drawY);
    cairo_scale(rawCr, rect.fitScale, rect.fitScale);

    for (const auto& stroke : committedStrokes) {
      drawStroke(rawCr, stroke);
    }
    if (drawActive) {
      drawStroke(rawCr, activeStroke_);
    }

    cairo_restore(rawCr);
  }

  cairo_set_source_rgba(rawCr, 0.0, 0.0, 0.0, 0.18);
  cairo_set_line_width(rawCr, 1.0);
  cairo_rectangle(rawCr, rect.drawX + 0.5, rect.drawY + 0.5,
                  std::max(0.0, rect.drawW - 1.0),
                  std::max(0.0, rect.drawH - 1.0));
  cairo_stroke(rawCr);
}

void PdfView::onDragBegin(double startX, double startY) {
  const auto rectOpt = computePageRect(get_width(), get_height());
  if (!rectOpt) {
    return;
  }
  const PageRect& rect = *rectOpt;

  if (startX < rect.drawX || startX > rect.drawX + rect.drawW ||
      startY < rect.drawY || startY > rect.drawY + rect.drawH) {
    return;
  }

  isDrawing_ = true;
  activePageIndex_ = documentState_.currentPageIndex();
  dragStartX_ = startX;
  dragStartY_ = startY;

  activeStroke_.style = defaultPenStyle_;
  activeStroke_.points.clear();
  activeStroke_.points.push_back(widgetToPagePoint(startX, startY, rect));
  queue_draw();
}

void PdfView::onDragUpdate(double offsetX, double offsetY) {
  if (!isDrawing_) {
    return;
  }
  appendPointToActiveStroke(dragStartX_ + offsetX, dragStartY_ + offsetY);
}

void PdfView::onDragEnd(double offsetX, double offsetY) {
  if (!isDrawing_) {
    return;
  }
  appendPointToActiveStroke(dragStartX_ + offsetX, dragStartY_ + offsetY);
  finishActiveStroke();
}

void PdfView::onDragCancel(Gdk::EventSequence* sequence) {
  (void)sequence;
  cancelActiveStroke();
}

void PdfView::appendPointToActiveStroke(double widgetX, double widgetY) {
  const auto rectOpt = computePageRect(get_width(), get_height());
  if (!rectOpt || activePageIndex_ != documentState_.currentPageIndex()) {
    finishActiveStroke();
    return;
  }

  const core::PointPt pt = widgetToPagePoint(widgetX, widgetY, *rectOpt);
  if (!activeStroke_.points.empty()) {
    const core::PointPt& prev = activeStroke_.points.back();
    const double dx = pt.x - prev.x;
    const double dy = pt.y - prev.y;
    if (dx * dx + dy * dy < kMinPointSpacingPt * kMinPointSpacingPt) {
      return;
    }
  }

  activeStroke_.points.push_back(pt);
  queue_draw();
}

}  // namespace sheetah::ui
