// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <gtkmm.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <utility>

#include "core/Annotations.hpp"
#include "core/DocumentState.hpp"
#include "core/Geometry.hpp"
#include "pdf/PdfRenderer.hpp"

namespace sheetah::ui {

enum class AnnotationTool {
  Pen,
  Eraser,
};

/// Canvas widget that displays the active PDF page and a separate freehand ink layer.
class PdfView : public Gtk::DrawingArea {
 public:
  PdfView(const core::DocumentState& documentState,
          core::DocumentAnnotations& annotations,
          pdf::PdfRenderer& renderer);
  ~PdfView() override;

  void setTool(AnnotationTool tool);
  [[nodiscard]] AnnotationTool tool() const noexcept;
  void setOnAnnotationsChanged(std::function<void()> callback);

  void setViewportWidget(Gtk::Widget* viewport);
  void onViewportResized();

  void setZoomMode(pdf::ZoomMode mode);
  void zoomIn();
  void zoomOut();
  [[nodiscard]] pdf::ZoomMode zoomMode() const noexcept;
  [[nodiscard]] int effectiveZoomPercent() const;
  [[nodiscard]] bool canZoomIn() const;
  [[nodiscard]] bool canZoomOut() const;

  void updateContentSize();
  void requestCurrentRender();
  void finishActiveStroke();
  void cancelActiveStroke();
  [[nodiscard]] std::optional<std::pair<double, double>> pagePointToWidget(
      core::PointPt pt) const;

 private:
  struct PageRect {
    double drawX = 0.0;
    double drawY = 0.0;
    double drawW = 0.0;
    double drawH = 0.0;
    double fitScale = 1.0;
    int availW = 0;
    int availH = 0;
    core::PageSizePt pageSize;
  };

  static constexpr int kPagePaddingPx = 16;
  static constexpr double kMinPointSpacingPt = 0.5;
  static constexpr double kEraserRadiusRefPt = 10.0;
  static constexpr double kZoomStep = 1.25;
  static constexpr double kMinZoomFactor = 0.25;
  static constexpr double kMaxZoomFactor = 4.0;

  [[nodiscard]] std::pair<int, int> viewportAvailSize(int fallbackW,
                                                      int fallbackH) const;
  [[nodiscard]] double effectiveZoomFactor() const;
  [[nodiscard]] std::optional<PageRect> computePageRect(int width,
                                                        int height) const;
  [[nodiscard]] core::PointPt widgetToPagePoint(double widgetX,
                                                double widgetY,
                                                const PageRect& rect) const;

  [[nodiscard]] int computeEraserRadiusPx() const;
  void updateCursor();
  void onResize(int width, int height);
  void onDraw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height);

  void onDragBegin(double startX, double startY);
  void onDragUpdate(double offsetX, double offsetY);
  void onDragEnd(double offsetX, double offsetY);
  void onDragCancel(Gdk::EventSequence* sequence);
  void appendPointToActiveStroke(double widgetX, double widgetY);
  void eraseAtWidgetPoint(double widgetX, double widgetY);

  const core::DocumentState& documentState_;
  core::DocumentAnnotations& annotations_;
  pdf::PdfRenderer& renderer_;
  Gtk::Widget* viewportWidget_ = nullptr;

  pdf::ZoomMode zoomMode_ = pdf::ZoomMode::FitPage;
  double zoomFactor_ = 1.0;
  int lastViewportW_ = 0;
  int lastViewportH_ = 0;

  AnnotationTool tool_ = AnnotationTool::Pen;
  GdkCursor* penCursor_ = nullptr;
  GdkCursor* eraserCursor_ = nullptr;
  int eraserCursorRadiusPx_ = 0;

  std::function<void()> onAnnotationsChanged_;
  core::StrokeStyle defaultPenStyle_;
  bool isDrawing_ = false;
  bool isErasing_ = false;
  std::size_t activePageIndex_ = 0;
  double dragStartX_ = 0.0;
  double dragStartY_ = 0.0;
  core::PointPt lastErasePoint_;
  core::Stroke activeStroke_;
};

}  // namespace sheetah::ui
