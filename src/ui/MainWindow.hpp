// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <adwaita.h>
#include <gtkmm.h>

#include <filesystem>
#include <memory>
#include <vector>

#include "core/Annotations.hpp"
#include "core/AppConfig.hpp"
#include "core/DocumentState.hpp"
#include "core/ScoreLibrary.hpp"
#include "pdf/PdfRenderer.hpp"
#include "ui/PdfView.hpp"

namespace sheetah::ui {

/// Main application window switching between the score list and single-page PDF viewer.
class MainWindow {
 public:
  MainWindow(Gtk::Application& app,
             const std::filesystem::path& configPath,
             const core::AppConfig& config,
             const core::LibraryScanResult& scanResult);
  ~MainWindow();

  MainWindow(const MainWindow&) = delete;
  MainWindow& operator=(const MainWindow&) = delete;
  MainWindow(MainWindow&&) = delete;
  MainWindow& operator=(MainWindow&&) = delete;

  void present();

 private:
  static void onWindowDestroyed(MainWindow* self);

  void openScore(const core::ScoreEntry& entry);
  void showLibrary();
  void goPrevPage();
  void goNextPage();
  void undo();
  void redo();
  void applyHistoryChange(const std::optional<core::HistoryChange>& change);
  void scrollPointIntoView(core::PointPt pt);
  void zoomIn();
  void zoomOut();
  void setZoomMode(pdf::ZoomMode mode);
  void resetScrollPosition();
  void updateNavigationUi();
  void updateAnnotationUi();
  void updateZoomUi();
  [[nodiscard]] bool isViewerActive() const;

  void onDocumentOpened(bool ok, std::vector<core::PageSizePt> pageSizes);
  void onPageRendered();
  bool onKeyPressed(guint keyval, guint keycode, Gdk::ModifierType state);

  std::filesystem::path scoresPath_;
  std::vector<core::ScoreEntry> scores_;
  core::DocumentState documentState_;
  core::DocumentAnnotations annotations_;
  std::unique_ptr<pdf::PdfRenderer> pdfRenderer_;

  AdwApplicationWindow* window_ = nullptr;
  AdwWindowTitle* titleWidget_ = nullptr;
  AdwStatusPage* errorPage_ = nullptr;
  Gtk::Stack* stack_ = nullptr;
  Gtk::ListBox* libraryListBox_ = nullptr;
  bool updatingZoomUi_ = false;
  Gtk::Button* backButton_ = nullptr;
  Gtk::MenuButton* zoomMenuButton_ = nullptr;
  Gtk::Label* zoomButtonLabel_ = nullptr;
  Gtk::Button* zoomOutButton_ = nullptr;
  Gtk::Button* zoomInButton_ = nullptr;
  Gtk::Label* zoomPercentLabel_ = nullptr;
  Gtk::ToggleButton* fitPageButton_ = nullptr;
  Gtk::ToggleButton* fitWidthButton_ = nullptr;
  Gtk::Box* navBox_ = nullptr;
  Gtk::Button* prevButton_ = nullptr;
  Gtk::Button* nextButton_ = nullptr;
  Gtk::Label* pageLabel_ = nullptr;
  Gtk::ToggleButton* penButton_ = nullptr;
  Gtk::ToggleButton* eraserButton_ = nullptr;
  Gtk::Button* undoButton_ = nullptr;
  Gtk::Button* redoButton_ = nullptr;
  Gtk::ScrolledWindow* viewerScrolled_ = nullptr;
  PdfView* pdfView_ = nullptr;
};

}  // namespace sheetah::ui
