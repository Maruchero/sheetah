// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <gtkmm.h>

#include "core/DocumentState.hpp"
#include "pdf/PdfRenderer.hpp"

namespace sheetah::ui {

/// Canvas widget that displays the active PDF page auto-fitted to the viewport.
class PdfView : public Gtk::DrawingArea {
 public:
  PdfView(const core::DocumentState& documentState,
          pdf::PdfRenderer& renderer);

  void requestCurrentRender();

 private:
  static constexpr int kPagePaddingPx = 16;

  void onResize(int width, int height);
  void onDraw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height);

  const core::DocumentState& documentState_;
  pdf::PdfRenderer& renderer_;
};

}  // namespace sheetah::ui
