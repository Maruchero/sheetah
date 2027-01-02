// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/PdfView.hpp"

#include <cairo.h>
#include <glib.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace sheetah::ui {

namespace {

// Reference A4 page diagonal (sqrt(595^2 + 842^2) pt) so stroke thickness and
// point spacing look consistent across standard and oversized-page PDFs.
constexpr double kReferencePageDiagonalPt = 1031.14;

double pageScaleForSize(core::PageSizePt pageSize) {
  const double diag = std::hypot(pageSize.width, pageSize.height);
  return diag > 0.0 ? diag / kReferencePageDiagonalPt : 1.0;
}

GdkCursor* createPenCursor(const core::StrokeStyle& penStyle) {
  constexpr int kSize = 24;
  constexpr int kHotspotX = 2;
  constexpr int kHotspotY = 22;

  GdkCursor* fallback = gdk_cursor_new_from_name("crosshair", nullptr);

  cairo_surface_t* surface =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kSize, kSize);
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    return fallback;
  }

  cairo_t* cr = cairo_create(surface);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

  auto tracePenOutline = [&]() {
    cairo_move_to(cr, 2.0, 22.0);
    cairo_line_to(cr, 8.5, 20.0);
    cairo_line_to(cr, 21.0, 7.5);
    cairo_line_to(cr, 16.5, 3.0);
    cairo_line_to(cr, 4.0, 15.5);
    cairo_close_path(cr);
  };

  // White outer halo so the cursor stays readable over black staff lines.
  tracePenOutline();
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
  cairo_set_line_width(cr, 2.6);
  cairo_stroke(cr);

  // Dark barrel.
  cairo_move_to(cr, 4.0, 15.5);
  cairo_line_to(cr, 16.5, 3.0);
  cairo_line_to(cr, 21.0, 7.5);
  cairo_line_to(cr, 8.5, 20.0);
  cairo_close_path(cr);
  cairo_set_source_rgb(cr, 0.18, 0.20, 0.22);
  cairo_fill(cr);

  // Light nib cone.
  cairo_move_to(cr, 2.0, 22.0);
  cairo_line_to(cr, 8.5, 20.0);
  cairo_line_to(cr, 4.0, 15.5);
  cairo_close_path(cr);
  cairo_set_source_rgb(cr, 0.95, 0.95, 0.93);
  cairo_fill(cr);

  // Ink-colored tip matching the active pen color.
  cairo_move_to(cr, 2.0, 22.0);
  cairo_line_to(cr, 4.6, 21.2);
  cairo_line_to(cr, 2.8, 19.4);
  cairo_close_path(cr);
  cairo_set_source_rgb(cr, penStyle.red, penStyle.green, penStyle.blue);
  cairo_fill(cr);

  // Crisp dark border.
  tracePenOutline();
  cairo_set_source_rgb(cr, 0.12, 0.12, 0.12);
  cairo_set_line_width(cr, 1.1);
  cairo_stroke(cr);

  cairo_destroy(cr);
  cairo_surface_flush(surface);

  const int stride = cairo_image_surface_get_stride(surface);
  const unsigned char* data = cairo_image_surface_get_data(surface);
  GBytes* bytes = g_bytes_new(data, static_cast<gsize>(stride * kSize));
  cairo_surface_destroy(surface);

#if G_BYTE_ORDER == G_LITTLE_ENDIAN
  constexpr GdkMemoryFormat kFormat = GDK_MEMORY_B8G8R8A8_PREMULTIPLIED;
#else
  constexpr GdkMemoryFormat kFormat = GDK_MEMORY_A8R8G8B8_PREMULTIPLIED;
#endif

  GdkTexture* texture = gdk_memory_texture_new(
      kSize, kSize, kFormat, bytes, static_cast<gsize>(stride));
  g_bytes_unref(bytes);

  GdkCursor* cursor =
      gdk_cursor_new_from_texture(texture, kHotspotX, kHotspotY, fallback);
  g_object_unref(texture);
  if (fallback != nullptr) {
    g_object_unref(fallback);
  }
  return cursor;
}

GdkCursor* createEraserCursor(int radiusPx) {
  constexpr double kPi = 3.14159265358979323846;
  const int r = std::clamp(radiusPx, 4, 48);
  const int pad = 3;
  const int size = 2 * (r + pad);
  const double center = static_cast<double>(size) * 0.5;
  const int hotspot = size / 2;

  GdkCursor* fallback = gdk_cursor_new_from_name("cell", nullptr);

  cairo_surface_t* surface =
      cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
  if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy(surface);
    return fallback;
  }

  cairo_t* cr = cairo_create(surface);

  // Translucent white fill showing the exact erased area while keeping notes
  // and strokes underneath readable, with a thin dark ring for contrast.
  cairo_arc(cr, center, center, static_cast<double>(r), 0.0, 2.0 * kPi);
  cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.55);
  cairo_fill_preserve(cr);

  cairo_set_source_rgba(cr, 0.12, 0.12, 0.12, 0.85);
  cairo_set_line_width(cr, 1.3);
  cairo_stroke(cr);

  cairo_destroy(cr);
  cairo_surface_flush(surface);

  const int stride = cairo_image_surface_get_stride(surface);
  const unsigned char* data = cairo_image_surface_get_data(surface);
  GBytes* bytes = g_bytes_new(data, static_cast<gsize>(stride * size));
  cairo_surface_destroy(surface);

#if G_BYTE_ORDER == G_LITTLE_ENDIAN
  constexpr GdkMemoryFormat kFormat = GDK_MEMORY_B8G8R8A8_PREMULTIPLIED;
#else
  constexpr GdkMemoryFormat kFormat = GDK_MEMORY_A8R8G8B8_PREMULTIPLIED;
#endif

  GdkTexture* texture =
      gdk_memory_texture_new(size, size, kFormat, bytes,
                             static_cast<gsize>(stride));
  g_bytes_unref(bytes);

  GdkCursor* cursor =
      gdk_cursor_new_from_texture(texture, hotspot, hotspot, fallback);
  g_object_unref(texture);
  if (fallback != nullptr) {
    g_object_unref(fallback);
  }
  return cursor;
}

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
  penCursor_ = createPenCursor(defaultPenStyle_);
  updateCursor();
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

PdfView::~PdfView() {
  if (penCursor_ != nullptr) {
    g_object_unref(penCursor_);
    penCursor_ = nullptr;
  }
  if (eraserCursor_ != nullptr) {
    g_object_unref(eraserCursor_);
    eraserCursor_ = nullptr;
  }
}

void PdfView::setTool(AnnotationTool tool) {
  if (tool_ == tool) {
    return;
  }
  finishActiveStroke();
  isErasing_ = false;
  tool_ = tool;
  updateCursor();
}

AnnotationTool PdfView::tool() const noexcept {
  return tool_;
}

void PdfView::setOnAnnotationsChanged(std::function<void()> callback) {
  onAnnotationsChanged_ = std::move(callback);
}

int PdfView::computeEraserRadiusPx() const {
  const auto rectOpt = computePageRect(get_width(), get_height());
  if (!rectOpt) {
    return 10;
  }
  const double radiusPt =
      kEraserRadiusRefPt * pageScaleForSize(rectOpt->pageSize);
  const double radiusPx = radiusPt * rectOpt->fitScale;
  return std::clamp(static_cast<int>(std::lround(radiusPx)), 4, 48);
}

void PdfView::updateCursor() {
  if (tool_ == AnnotationTool::Eraser) {
    const int radiusPx = computeEraserRadiusPx();
    if (eraserCursor_ == nullptr || radiusPx != eraserCursorRadiusPx_) {
      if (eraserCursor_ != nullptr) {
        g_object_unref(eraserCursor_);
      }
      eraserCursor_ = createEraserCursor(radiusPx);
      eraserCursorRadiusPx_ = radiusPx;
    }
    gtk_widget_set_cursor(GTK_WIDGET(gobj()), eraserCursor_);
  } else {
    gtk_widget_set_cursor(GTK_WIDGET(gobj()), penCursor_);
  }
}

void PdfView::setViewportWidget(Gtk::Widget* viewport) {
  viewportWidget_ = viewport;
}

void PdfView::onViewportResized() {
  if (viewportWidget_ == nullptr) {
    return;
  }
  const int vpW = viewportWidget_->get_width();
  const int vpH = viewportWidget_->get_height();
  if (vpW <= 0 || vpH <= 0) {
    return;
  }
  if (vpW == lastViewportW_ && vpH == lastViewportH_) {
    return;
  }
  lastViewportW_ = vpW;
  lastViewportH_ = vpH;
  updateContentSize();
  requestCurrentRender();
  queue_draw();
}

void PdfView::setZoomMode(pdf::ZoomMode mode) {
  zoomMode_ = mode;
  if (mode == pdf::ZoomMode::FitPage) {
    zoomFactor_ = 1.0;
  }
  updateContentSize();
  requestCurrentRender();
  queue_draw();
}

void PdfView::zoomIn() {
  const double current = effectiveZoomFactor();
  zoomMode_ = pdf::ZoomMode::Custom;
  zoomFactor_ = std::min(kMaxZoomFactor, current * kZoomStep);
  updateContentSize();
  requestCurrentRender();
  queue_draw();
}

void PdfView::zoomOut() {
  const double current = effectiveZoomFactor();
  zoomMode_ = pdf::ZoomMode::Custom;
  zoomFactor_ = std::max(kMinZoomFactor, current / kZoomStep);
  updateContentSize();
  requestCurrentRender();
  queue_draw();
}

pdf::ZoomMode PdfView::zoomMode() const noexcept {
  return zoomMode_;
}

std::pair<int, int> PdfView::viewportAvailSize(int fallbackW,
                                               int fallbackH) const {
  int vpW = fallbackW;
  int vpH = fallbackH;
  if (viewportWidget_ != nullptr && viewportWidget_->get_width() > 0 &&
      viewportWidget_->get_height() > 0) {
    vpW = viewportWidget_->get_width();
    vpH = viewportWidget_->get_height();
  }
  return {std::max(1, vpW - 2 * kPagePaddingPx),
          std::max(1, vpH - 2 * kPagePaddingPx)};
}

double PdfView::effectiveZoomFactor() const {
  if (zoomMode_ == pdf::ZoomMode::Custom) {
    return zoomFactor_;
  }
  if (zoomMode_ == pdf::ZoomMode::FitPage || !documentState_.hasDocument()) {
    return 1.0;
  }

  const auto pageSizeOpt = documentState_.currentPageSize();
  if (!pageSizeOpt || !pageSizeOpt->isValid()) {
    return 1.0;
  }

  const auto [availW, availH] = viewportAvailSize(get_width(), get_height());
  const double fitPageScale = pdf::computePageDisplayScale(
      *pageSizeOpt, availW, availH, pdf::ZoomMode::FitPage, 1.0);
  const double activeScale = pdf::computePageDisplayScale(
      *pageSizeOpt, availW, availH, zoomMode_, zoomFactor_);
  if (fitPageScale <= 0.0) {
    return 1.0;
  }
  return activeScale / fitPageScale;
}

int PdfView::effectiveZoomPercent() const {
  return static_cast<int>(std::lround(effectiveZoomFactor() * 100.0));
}

bool PdfView::canZoomIn() const {
  return effectiveZoomFactor() < kMaxZoomFactor - 1e-3;
}

bool PdfView::canZoomOut() const {
  return effectiveZoomFactor() > kMinZoomFactor + 1e-3;
}

void PdfView::updateContentSize() {
  if (!documentState_.hasDocument() || zoomMode_ == pdf::ZoomMode::FitPage) {
    set_content_width(0);
    set_content_height(0);
    return;
  }

  const auto pageSizeOpt = documentState_.currentPageSize();
  if (!pageSizeOpt || !pageSizeOpt->isValid()) {
    return;
  }

  const auto [availW, availH] = viewportAvailSize(get_width(), get_height());
  const double displayScale = pdf::computePageDisplayScale(
      *pageSizeOpt, availW, availH, zoomMode_, zoomFactor_);
  if (displayScale <= 0.0) {
    return;
  }

  const int reqW =
      static_cast<int>(std::ceil(pageSizeOpt->width * displayScale)) +
      2 * kPagePaddingPx;
  const int reqH =
      static_cast<int>(std::ceil(pageSizeOpt->height * displayScale)) +
      2 * kPagePaddingPx;

  set_content_width(zoomMode_ == pdf::ZoomMode::FitWidth ? 0 : reqW);
  set_content_height(reqH);
}

void PdfView::requestCurrentRender() {
  if (!documentState_.hasDocument()) {
    return;
  }

  const int fallbackW = get_width();
  const int fallbackH = get_height();
  int vpW = fallbackW;
  int vpH = fallbackH;
  if (viewportWidget_ != nullptr && viewportWidget_->get_width() > 0 &&
      viewportWidget_->get_height() > 0) {
    vpW = viewportWidget_->get_width();
    vpH = viewportWidget_->get_height();
  }
  if (vpW <= 0 || vpH <= 0) {
    return;
  }

  const int availW = std::max(1, vpW - 2 * kPagePaddingPx);
  const int availH = std::max(1, vpH - 2 * kPagePaddingPx);
  renderer_.requestRender(documentState_.currentPageIndex(), availW, availH,
                          zoomMode_, zoomFactor_, get_scale_factor());
  if (tool_ == AnnotationTool::Eraser) {
    updateCursor();
  }
}

void PdfView::finishActiveStroke() {
  bool changed = false;
  if (isErasing_) {
    isErasing_ = false;
    annotations_.endEraseBatch();
    changed = true;
  }
  if (isDrawing_) {
    isDrawing_ = false;
    if (!activeStroke_.points.empty()) {
      annotations_.addStroke(activePageIndex_, std::move(activeStroke_));
      changed = true;
    }
    activeStroke_.points.clear();
    queue_draw();
  }
  if (changed && onAnnotationsChanged_) {
    onAnnotationsChanged_();
  }
}

void PdfView::cancelActiveStroke() {
  if (isErasing_) {
    isErasing_ = false;
    annotations_.endEraseBatch();
    if (onAnnotationsChanged_) {
      onAnnotationsChanged_();
    }
  }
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

  const auto [availW, availH] = viewportAvailSize(width, height);
  const double fitScale = pdf::computePageDisplayScale(
      *pageSizeOpt, availW, availH, zoomMode_, zoomFactor_);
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

std::optional<std::pair<double, double>> PdfView::pagePointToWidget(
    core::PointPt pt) const {
  const auto rectOpt = computePageRect(get_width(), get_height());
  if (!rectOpt) {
    return std::nullopt;
  }
  return std::pair<double, double>{
      rectOpt->drawX + pt.x * rectOpt->fitScale,
      rectOpt->drawY + pt.y * rectOpt->fitScale,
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
  const int zoomKey = pdf::zoomFactorToKey(zoomFactor_);
  const auto cached = renderer_.cachedPage(currentPage);

  if (!cached || cached->availWidth != rect.availW ||
      cached->availHeight != rect.availH || cached->zoomMode != zoomMode_ ||
      cached->zoomKey != zoomKey || cached->scaleFactor != scaleFactor) {
    renderer_.requestRender(currentPage, rect.availW, rect.availH, zoomMode_,
                            zoomFactor_, scaleFactor);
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

  activePageIndex_ = documentState_.currentPageIndex();
  dragStartX_ = startX;
  dragStartY_ = startY;

  if (tool_ == AnnotationTool::Eraser) {
    isErasing_ = true;
    annotations_.beginEraseBatch();
    lastErasePoint_ = widgetToPagePoint(startX, startY, rect);
    const double radiusPt = kEraserRadiusRefPt * pageScaleForSize(rect.pageSize);
    if (annotations_.eraseStrokesNear(activePageIndex_, lastErasePoint_,
                                      radiusPt)) {
      queue_draw();
    }
    return;
  }

  isDrawing_ = true;
  activeStroke_.style = defaultPenStyle_;
  activeStroke_.style.widthPt =
      defaultPenStyle_.widthPt * pageScaleForSize(rect.pageSize);
  activeStroke_.points.clear();
  activeStroke_.points.push_back(widgetToPagePoint(startX, startY, rect));
  queue_draw();
}

void PdfView::onDragUpdate(double offsetX, double offsetY) {
  if (isErasing_) {
    eraseAtWidgetPoint(dragStartX_ + offsetX, dragStartY_ + offsetY);
    return;
  }
  if (!isDrawing_) {
    return;
  }
  appendPointToActiveStroke(dragStartX_ + offsetX, dragStartY_ + offsetY);
}

void PdfView::onDragEnd(double offsetX, double offsetY) {
  if (isErasing_) {
    eraseAtWidgetPoint(dragStartX_ + offsetX, dragStartY_ + offsetY);
    if (isErasing_) {
      isErasing_ = false;
      annotations_.endEraseBatch();
      if (onAnnotationsChanged_) {
        onAnnotationsChanged_();
      }
    }
    return;
  }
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

void PdfView::eraseAtWidgetPoint(double widgetX, double widgetY) {
  const auto rectOpt = computePageRect(get_width(), get_height());
  if (!rectOpt || activePageIndex_ != documentState_.currentPageIndex()) {
    isErasing_ = false;
    annotations_.endEraseBatch();
    if (onAnnotationsChanged_) {
      onAnnotationsChanged_();
    }
    return;
  }

  const core::PointPt current = widgetToPagePoint(widgetX, widgetY, *rectOpt);
  const double radiusPt =
      kEraserRadiusRefPt * pageScaleForSize(rectOpt->pageSize);
  const double dx = current.x - lastErasePoint_.x;
  const double dy = current.y - lastErasePoint_.y;
  const double dist = std::hypot(dx, dy);

  bool erasedAny = false;
  if (dist > radiusPt) {
    const int steps = std::max(1, static_cast<int>(std::ceil(dist / radiusPt)));
    for (int i = 1; i <= steps; ++i) {
      const double t = static_cast<double>(i) / static_cast<double>(steps);
      const core::PointPt sample{
          .x = lastErasePoint_.x + t * dx,
          .y = lastErasePoint_.y + t * dy,
      };
      if (annotations_.eraseStrokesNear(activePageIndex_, sample, radiusPt)) {
        erasedAny = true;
      }
    }
  } else {
    erasedAny =
        annotations_.eraseStrokesNear(activePageIndex_, current, radiusPt);
  }

  lastErasePoint_ = current;
  if (erasedAny) {
    queue_draw();
  }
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
    const double minSpacing =
        kMinPointSpacingPt * pageScaleForSize(rectOpt->pageSize);
    if (dx * dx + dy * dy < minSpacing * minSpacing) {
      return;
    }
  }

  activeStroke_.points.push_back(pt);
  queue_draw();
}

}  // namespace sheetah::ui
