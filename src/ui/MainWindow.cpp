// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/MainWindow.hpp"

#include <gdk/gdkkeysyms.h>

#include <algorithm>
#include <string>
#include <utility>

namespace sheetah::ui {

MainWindow::MainWindow(Gtk::Application& app,
                       const std::filesystem::path& configPath,
                       const core::AppConfig& config,
                       const core::LibraryScanResult& scanResult)
    : scoresPath_(config.scoresPath),
      scores_(scanResult.entries),
      pdfRenderer_(std::make_unique<pdf::PdfRenderer>()) {
  pdfRenderer_->setCallbacks(
      [this](bool ok, std::vector<core::PageSizePt> pageSizes) {
        onDocumentOpened(ok, std::move(pageSizes));
      },
      [this]() { onPageRendered(); });

  GtkWidget* win = adw_application_window_new(GTK_APPLICATION(app.gobj()));
  window_ = ADW_APPLICATION_WINDOW(win);
  gtk_window_set_default_size(GTK_WINDOW(window_), 925, 700);

  g_signal_connect_swapped(window_, "destroy",
                           G_CALLBACK(&MainWindow::onWindowDestroyed), this);

  GtkWidget* toolbarView = adw_toolbar_view_new();
  GtkWidget* headerBar = adw_header_bar_new();

  titleWidget_ =
      ADW_WINDOW_TITLE(adw_window_title_new("Sheetah", scoresPath_.string().c_str()));
  adw_header_bar_set_title_widget(ADW_HEADER_BAR(headerBar),
                                  GTK_WIDGET(titleWidget_));

  backButton_ = Gtk::make_managed<Gtk::Button>();
  backButton_->set_icon_name("go-previous-symbolic");
  backButton_->set_tooltip_text("Back to scores (Esc)");
  backButton_->set_visible(false);
  backButton_->signal_clicked().connect(
      sigc::mem_fun(*this, &MainWindow::showLibrary));
  adw_header_bar_pack_start(ADW_HEADER_BAR(headerBar),
                            GTK_WIDGET(backButton_->gobj()));

  zoomMenuButton_ = Gtk::make_managed<Gtk::MenuButton>();
  zoomMenuButton_->set_tooltip_text("Zoom and fit mode");
  zoomMenuButton_->set_visible(false);

  auto* zoomButtonContent =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  auto* zoomIcon = Gtk::make_managed<Gtk::Image>();
  zoomIcon->set_from_icon_name("edit-find-symbolic");
  zoomButtonLabel_ = Gtk::make_managed<Gtk::Label>("100%");
  zoomButtonLabel_->add_css_class("numeric");
  auto* zoomChevron = Gtk::make_managed<Gtk::Image>();
  zoomChevron->set_from_icon_name("pan-down-symbolic");
  zoomButtonContent->append(*zoomIcon);
  zoomButtonContent->append(*zoomButtonLabel_);
  zoomButtonContent->append(*zoomChevron);
  zoomMenuButton_->set_child(*zoomButtonContent);

  auto* zoomPopover = Gtk::make_managed<Gtk::Popover>();
  auto* zoomPopoverBox =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
  zoomPopoverBox->set_margin_top(6);
  zoomPopoverBox->set_margin_bottom(6);
  zoomPopoverBox->set_margin_start(6);
  zoomPopoverBox->set_margin_end(6);

  auto* zoomStepRow =
      Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  zoomStepRow->set_halign(Gtk::Align::CENTER);

  zoomOutButton_ = Gtk::make_managed<Gtk::Button>();
  zoomOutButton_->set_icon_name("zoom-out-symbolic");
  zoomOutButton_->add_css_class("flat");
  zoomOutButton_->set_tooltip_text("Zoom out (Ctrl+-)");
  zoomOutButton_->signal_clicked().connect(
      sigc::mem_fun(*this, &MainWindow::zoomOut));

  zoomPercentLabel_ = Gtk::make_managed<Gtk::Label>("100%");
  zoomPercentLabel_->add_css_class("numeric");
  zoomPercentLabel_->set_width_chars(5);

  zoomInButton_ = Gtk::make_managed<Gtk::Button>();
  zoomInButton_->set_icon_name("zoom-in-symbolic");
  zoomInButton_->add_css_class("flat");
  zoomInButton_->set_tooltip_text("Zoom in (Ctrl++)");
  zoomInButton_->signal_clicked().connect(
      sigc::mem_fun(*this, &MainWindow::zoomIn));

  zoomStepRow->append(*zoomOutButton_);
  zoomStepRow->append(*zoomPercentLabel_);
  zoomStepRow->append(*zoomInButton_);

  auto* zoomSeparator =
      Gtk::make_managed<Gtk::Separator>(Gtk::Orientation::HORIZONTAL);

  fitPageButton_ = Gtk::make_managed<Gtk::ToggleButton>("Fit to Page");
  fitPageButton_->add_css_class("flat");
  fitPageButton_->set_tooltip_text("Fit to Page (Ctrl+0)");
  fitPageButton_->signal_toggled().connect([this]() {
    if (updatingZoomUi_) {
      return;
    }
    setZoomMode(pdf::ZoomMode::FitPage);
  });

  fitWidthButton_ = Gtk::make_managed<Gtk::ToggleButton>("Fit to Width");
  fitWidthButton_->add_css_class("flat");
  fitWidthButton_->set_tooltip_text("Fit to Width (Ctrl+1)");
  fitWidthButton_->signal_toggled().connect([this]() {
    if (updatingZoomUi_) {
      return;
    }
    setZoomMode(pdf::ZoomMode::FitWidth);
  });

  zoomPopoverBox->append(*zoomStepRow);
  zoomPopoverBox->append(*zoomSeparator);
  zoomPopoverBox->append(*fitPageButton_);
  zoomPopoverBox->append(*fitWidthButton_);
  zoomPopover->set_child(*zoomPopoverBox);
  zoomMenuButton_->set_popover(*zoomPopover);

  adw_header_bar_pack_start(ADW_HEADER_BAR(headerBar),
                            GTK_WIDGET(zoomMenuButton_->gobj()));

  navBox_ = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
  navBox_->set_visible(false);

  prevButton_ = Gtk::make_managed<Gtk::Button>();
  prevButton_->set_icon_name("go-previous-symbolic");
  prevButton_->set_tooltip_text("Previous page (Left / Page Up)");
  prevButton_->signal_clicked().connect(
      sigc::mem_fun(*this, &MainWindow::goPrevPage));

  pageLabel_ = Gtk::make_managed<Gtk::Label>("Page 0 / 0");
  pageLabel_->add_css_class("numeric");
  pageLabel_->set_margin_start(4);
  pageLabel_->set_margin_end(4);

  nextButton_ = Gtk::make_managed<Gtk::Button>();
  nextButton_->set_icon_name("go-next-symbolic");
  nextButton_->set_tooltip_text("Next page (Right / Page Down)");
  nextButton_->signal_clicked().connect(
      sigc::mem_fun(*this, &MainWindow::goNextPage));

  navBox_->append(*prevButton_);
  navBox_->append(*pageLabel_);
  navBox_->append(*nextButton_);
  adw_header_bar_pack_end(ADW_HEADER_BAR(headerBar),
                          GTK_WIDGET(navBox_->gobj()));

  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbarView), headerBar);

  stack_ = Gtk::make_managed<Gtk::Stack>();
  stack_->set_transition_type(Gtk::StackTransitionType::SLIDE_LEFT_RIGHT);

  // Library page
  auto* scrolled = Gtk::make_managed<Gtk::ScrolledWindow>();
  scrolled->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);

  GtkWidget* clamp = adw_clamp_new();
  adw_clamp_set_maximum_size(ADW_CLAMP(clamp), 720);

  if (!scanResult.directoryExists || scanResult.entries.empty()) {
    GtkWidget* status = adw_status_page_new();
    if (!scanResult.directoryExists) {
      adw_status_page_set_title(ADW_STATUS_PAGE(status),
                                "Scores folder not found");
      const std::string description =
          "Checked: " + scoresPath_.string() +
          "\nConfig file: " + configPath.string();
      adw_status_page_set_description(ADW_STATUS_PAGE(status),
                                      description.c_str());
    } else {
      adw_status_page_set_title(ADW_STATUS_PAGE(status), "No PDF files found");
      const std::string description =
          "No .pdf files were found in " + scoresPath_.string();
      adw_status_page_set_description(ADW_STATUS_PAGE(status),
                                      description.c_str());
    }
    adw_status_page_set_icon_name(ADW_STATUS_PAGE(status),
                                  "folder-music-symbolic");
    adw_clamp_set_child(ADW_CLAMP(clamp), status);
  } else {
    auto* container =
        Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
    container->set_margin_top(24);
    container->set_margin_bottom(24);
    container->set_margin_start(16);
    container->set_margin_end(16);

    const std::size_t count = scores_.size();
    const std::string countText =
        std::to_string(count) + (count == 1 ? " PDF file" : " PDF files");
    auto* countLabel = Gtk::make_managed<Gtk::Label>(countText);
    countLabel->set_xalign(0.0f);
    countLabel->add_css_class("dim-label");
    container->append(*countLabel);

    libraryListBox_ = Gtk::make_managed<Gtk::ListBox>();
    auto* listBox = libraryListBox_;
    listBox->set_selection_mode(Gtk::SelectionMode::SINGLE);
    listBox->set_activate_on_single_click(true);
    listBox->add_css_class("boxed-list");

    for (const auto& entry : scores_) {
      auto* label = Gtk::make_managed<Gtk::Label>();
      label->set_text(entry.fileName);
      label->set_xalign(0.0f);
      label->set_ellipsize(Pango::EllipsizeMode::MIDDLE);
      label->set_margin_top(12);
      label->set_margin_bottom(12);
      label->set_margin_start(16);
      label->set_margin_end(16);

      auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
      row->set_activatable(true);
      row->set_child(*label);
      listBox->append(*row);
    }

    listBox->signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
      if (row == nullptr) {
        return;
      }
      const int index = row->get_index();
      if (index >= 0 && static_cast<std::size_t>(index) < scores_.size()) {
        openScore(scores_[static_cast<std::size_t>(index)]);
      }
    });

    container->append(*listBox);
    adw_clamp_set_child(ADW_CLAMP(clamp), GTK_WIDGET(container->gobj()));
  }

  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled->gobj()), clamp);
  stack_->add(*scrolled, "library");

  // Viewer page with floating rounded Pen / Eraser toolbar overlay
  auto cssProvider = Gtk::CssProvider::create();
  cssProvider->load_from_data(R"(
    .floating-tool-bar {
      background-color: @headerbar_bg_color;
      border: 1px solid @borders;
      border-radius: 9999px;
      padding: 4px;
      box-shadow: 0 3px 10px alpha(black, 0.18);
    }
    .floating-tool-bar button {
      border-radius: 9999px;
      padding: 6px 14px;
    }
  )");
  if (auto display = Gdk::Display::get_default()) {
    Gtk::StyleContext::add_provider_for_display(
        display, cssProvider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  }

  auto* viewerOverlay = Gtk::make_managed<Gtk::Overlay>();
  viewerScrolled_ = Gtk::make_managed<Gtk::ScrolledWindow>();
  viewerScrolled_->set_policy(Gtk::PolicyType::AUTOMATIC,
                              Gtk::PolicyType::AUTOMATIC);
  pdfView_ =
      Gtk::make_managed<PdfView>(documentState_, annotations_, *pdfRenderer_);
  pdfView_->setViewportWidget(viewerScrolled_);
  pdfView_->setOnAnnotationsChanged([this]() { updateAnnotationUi(); });
  viewerScrolled_->set_child(*pdfView_);
  viewerOverlay->set_child(*viewerScrolled_);

  auto onViewportChanged = [this]() {
    pdfView_->onViewportResized();
    updateZoomUi();
  };
  if (auto hadj = viewerScrolled_->get_hadjustment()) {
    hadj->signal_changed().connect(onViewportChanged);
  }
  if (auto vadj = viewerScrolled_->get_vadjustment()) {
    vadj->signal_changed().connect(onViewportChanged);
  }

  auto* toolBar = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
  toolBar->set_halign(Gtk::Align::CENTER);
  toolBar->set_valign(Gtk::Align::END);
  toolBar->set_margin_bottom(20);
  toolBar->add_css_class("floating-tool-bar");

  auto makeToolButton = [](const char* iconName, const char* labelText) {
    auto* button = Gtk::make_managed<Gtk::ToggleButton>();
    button->add_css_class("flat");
    button->set_tooltip_text(labelText);

    auto* content =
        Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name(iconName);
    auto* label = Gtk::make_managed<Gtk::Label>(labelText);
    content->append(*icon);
    content->append(*label);
    button->set_child(*content);
    return button;
  };

  penButton_ = makeToolButton("document-edit-symbolic", "Pen");
  eraserButton_ = makeToolButton("edit-clear-symbolic", "Eraser");
  eraserButton_->set_group(*penButton_);
  penButton_->set_active(true);

  penButton_->signal_toggled().connect([this]() {
    if (penButton_->get_active()) {
      pdfView_->setTool(AnnotationTool::Pen);
    }
  });
  eraserButton_->signal_toggled().connect([this]() {
    if (eraserButton_->get_active()) {
      pdfView_->setTool(AnnotationTool::Eraser);
    }
  });

  auto* separator = Gtk::make_managed<Gtk::Separator>(Gtk::Orientation::VERTICAL);
  separator->set_margin_top(6);
  separator->set_margin_bottom(6);
  separator->set_margin_start(4);
  separator->set_margin_end(4);

  undoButton_ = Gtk::make_managed<Gtk::Button>();
  undoButton_->set_icon_name("edit-undo-symbolic");
  undoButton_->add_css_class("flat");
  undoButton_->set_tooltip_text("Undo (Ctrl+Z)");
  undoButton_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::undo));

  redoButton_ = Gtk::make_managed<Gtk::Button>();
  redoButton_->set_icon_name("edit-redo-symbolic");
  redoButton_->add_css_class("flat");
  redoButton_->set_tooltip_text("Redo (Ctrl+Shift+Z / Ctrl+Y)");
  redoButton_->signal_clicked().connect(sigc::mem_fun(*this, &MainWindow::redo));

  toolBar->append(*penButton_);
  toolBar->append(*eraserButton_);
  toolBar->append(*separator);
  toolBar->append(*undoButton_);
  toolBar->append(*redoButton_);
  updateAnnotationUi();
  updateZoomUi();
  viewerOverlay->add_overlay(*toolBar);

  stack_->add(*viewerOverlay, "viewer");

  // Error page (for unreadable/invalid PDFs)
  GtkWidget* errorWidget = adw_status_page_new();
  errorPage_ = ADW_STATUS_PAGE(errorWidget);
  adw_status_page_set_title(errorPage_, "Could not open PDF");
  adw_status_page_set_icon_name(errorPage_, "dialog-error-symbolic");
  gtk_stack_add_named(stack_->gobj(), errorWidget, "error");

  stack_->set_visible_child("library");

  auto keyController = Gtk::EventControllerKey::create();
  keyController->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  keyController->signal_key_pressed().connect(
      sigc::mem_fun(*this, &MainWindow::onKeyPressed), false);
  gtk_widget_add_controller(GTK_WIDGET(window_),
                            GTK_EVENT_CONTROLLER(keyController->gobj_copy()));

  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbarView),
                               GTK_WIDGET(stack_->gobj()));
  adw_application_window_set_content(window_, toolbarView);
}

MainWindow::~MainWindow() {
  if (window_ != nullptr) {
    gtk_window_destroy(GTK_WINDOW(window_));
    window_ = nullptr;
  }
  pdfRenderer_.reset();
}

void MainWindow::present() {
  if (window_ != nullptr) {
    gtk_window_present(GTK_WINDOW(window_));
  }
}

void MainWindow::onWindowDestroyed(MainWindow* self) {
  self->window_ = nullptr;
}

void MainWindow::openScore(const core::ScoreEntry& entry) {
  pdfView_->cancelActiveStroke();
  annotations_.clear();
  documentState_.clear();
  pdfView_->setZoomMode(pdf::ZoomMode::FitPage);
  adw_window_title_set_title(titleWidget_, entry.fileName.c_str());
  adw_window_title_set_subtitle(titleWidget_, "Loading...");
  backButton_->set_visible(true);
  zoomMenuButton_->set_visible(true);
  navBox_->set_visible(true);
  updateNavigationUi();
  updateAnnotationUi();
  updateZoomUi();
  resetScrollPosition();

  stack_->set_visible_child("viewer");
  pdfRenderer_->openDocument(entry.filePath);
}

void MainWindow::showLibrary() {
  pdfView_->cancelActiveStroke();
  annotations_.clear();
  documentState_.clear();
  pdfRenderer_->closeDocument();
  pdfView_->updateContentSize();
  pdfView_->queue_draw();

  backButton_->set_visible(false);
  zoomMenuButton_->set_visible(false);
  navBox_->set_visible(false);
  updateAnnotationUi();
  updateZoomUi();
  adw_window_title_set_title(titleWidget_, "Sheetah");
  adw_window_title_set_subtitle(titleWidget_, scoresPath_.string().c_str());
  stack_->set_visible_child("library");

  // Restore keyboard focus to the score list after hiding viewer/headerbar controls.
  if (libraryListBox_ != nullptr) {
    Glib::signal_idle().connect_once([this]() {
      if (window_ == nullptr || libraryListBox_ == nullptr ||
          stack_->get_visible_child_name() != "library") {
        return;
      }
      if (Gtk::ListBoxRow* selected = libraryListBox_->get_selected_row()) {
        selected->grab_focus();
      } else if (Gtk::ListBoxRow* first = libraryListBox_->get_row_at_index(0)) {
        libraryListBox_->select_row(*first);
        first->grab_focus();
      }
    });
  }
}

void MainWindow::goPrevPage() {
  if (!isViewerActive()) {
    return;
  }
  pdfView_->finishActiveStroke();
  if (!documentState_.prevPage()) {
    return;
  }
  updateNavigationUi();
  updateZoomUi();
  pdfView_->updateContentSize();
  resetScrollPosition();
  pdfView_->requestCurrentRender();
  pdfView_->queue_draw();
}

void MainWindow::goNextPage() {
  if (!isViewerActive()) {
    return;
  }
  pdfView_->finishActiveStroke();
  if (!documentState_.nextPage()) {
    return;
  }
  updateNavigationUi();
  updateZoomUi();
  pdfView_->updateContentSize();
  resetScrollPosition();
  pdfView_->requestCurrentRender();
  pdfView_->queue_draw();
}

void MainWindow::undo() {
  if (!isViewerActive()) {
    return;
  }
  pdfView_->finishActiveStroke();
  applyHistoryChange(annotations_.undo());
  updateAnnotationUi();
}

void MainWindow::redo() {
  if (!isViewerActive()) {
    return;
  }
  pdfView_->finishActiveStroke();
  applyHistoryChange(annotations_.redo());
  updateAnnotationUi();
}

void MainWindow::applyHistoryChange(
    const std::optional<core::HistoryChange>& change) {
  if (!change) {
    return;
  }

  bool pageChanged = false;
  if (change->pageIndex != documentState_.currentPageIndex() &&
      documentState_.goToPage(change->pageIndex)) {
    pageChanged = true;
    updateNavigationUi();
    updateZoomUi();
    pdfView_->updateContentSize();
    pdfView_->requestCurrentRender();
  }
  pdfView_->queue_draw();

  if (change->focusPoint) {
    const core::PointPt pt = *change->focusPoint;
    if (pageChanged) {
      Glib::signal_idle().connect_once([this, pt]() {
        if (window_ != nullptr && isViewerActive()) {
          scrollPointIntoView(pt);
        }
      });
    } else {
      scrollPointIntoView(pt);
    }
  }
}

void MainWindow::scrollPointIntoView(core::PointPt pt) {
  if (viewerScrolled_ == nullptr || pdfView_ == nullptr) {
    return;
  }
  const auto widgetPtOpt = pdfView_->pagePointToWidget(pt);
  if (!widgetPtOpt) {
    return;
  }

  auto ensureVisible = [](const Glib::RefPtr<Gtk::Adjustment>& adj,
                          double pos) {
    if (!adj) {
      return;
    }
    const double pageSize = adj->get_page_size();
    const double lower = adj->get_lower();
    const double upper = adj->get_upper();
    const double value = adj->get_value();
    const double maxVal = std::max(lower, upper - pageSize);
    if (pos < value || pos > value + pageSize) {
      adj->set_value(std::clamp(pos - 0.5 * pageSize, lower, maxVal));
    }
  };

  ensureVisible(viewerScrolled_->get_hadjustment(), widgetPtOpt->first);
  ensureVisible(viewerScrolled_->get_vadjustment(), widgetPtOpt->second);
}

void MainWindow::zoomIn() {
  if (!isViewerActive() || !documentState_.hasDocument()) {
    return;
  }
  pdfView_->finishActiveStroke();
  pdfView_->zoomIn();
  updateZoomUi();
}

void MainWindow::zoomOut() {
  if (!isViewerActive() || !documentState_.hasDocument()) {
    return;
  }
  pdfView_->finishActiveStroke();
  pdfView_->zoomOut();
  updateZoomUi();
}

void MainWindow::setZoomMode(pdf::ZoomMode mode) {
  if (!isViewerActive() || !documentState_.hasDocument()) {
    updateZoomUi();
    return;
  }
  pdfView_->finishActiveStroke();
  pdfView_->setZoomMode(mode);
  updateZoomUi();
}

void MainWindow::resetScrollPosition() {
  if (viewerScrolled_ == nullptr) {
    return;
  }
  if (auto vadj = viewerScrolled_->get_vadjustment()) {
    vadj->set_value(0.0);
  }
  if (auto hadj = viewerScrolled_->get_hadjustment()) {
    hadj->set_value(0.0);
  }
}

void MainWindow::updateNavigationUi() {
  if (!documentState_.hasDocument()) {
    pageLabel_->set_text("Page 0 / 0");
    prevButton_->set_sensitive(false);
    nextButton_->set_sensitive(false);
    return;
  }

  const std::size_t current = documentState_.currentPageIndex() + 1;
  const std::size_t total = documentState_.pageCount();
  pageLabel_->set_text("Page " + std::to_string(current) + " / " +
                       std::to_string(total));
  prevButton_->set_sensitive(documentState_.canGoPrev());
  nextButton_->set_sensitive(documentState_.canGoNext());
}

void MainWindow::updateAnnotationUi() {
  if (undoButton_ != nullptr) {
    undoButton_->set_sensitive(annotations_.canUndo());
  }
  if (redoButton_ != nullptr) {
    redoButton_->set_sensitive(annotations_.canRedo());
  }
}

void MainWindow::updateZoomUi() {
  if (zoomMenuButton_ == nullptr || pdfView_ == nullptr) {
    return;
  }

  const pdf::ZoomMode mode = pdfView_->zoomMode();
  const int percent = pdfView_->effectiveZoomPercent();
  const std::string percentText = std::to_string(percent) + "%";
  if (zoomButtonLabel_ != nullptr) {
    zoomButtonLabel_->set_text(percentText);
  }

  if (zoomPercentLabel_ != nullptr) {
    zoomPercentLabel_->set_text(percentText);
  }

  const bool hasDoc = documentState_.hasDocument();
  zoomMenuButton_->set_sensitive(hasDoc);
  if (zoomInButton_ != nullptr) {
    zoomInButton_->set_sensitive(hasDoc && pdfView_->canZoomIn());
  }
  if (zoomOutButton_ != nullptr) {
    zoomOutButton_->set_sensitive(hasDoc && pdfView_->canZoomOut());
  }

  updatingZoomUi_ = true;
  if (fitPageButton_ != nullptr) {
    fitPageButton_->set_active(mode == pdf::ZoomMode::FitPage);
    fitPageButton_->set_sensitive(hasDoc);
  }
  if (fitWidthButton_ != nullptr) {
    fitWidthButton_->set_active(mode == pdf::ZoomMode::FitWidth);
    fitWidthButton_->set_sensitive(hasDoc);
  }
  updatingZoomUi_ = false;
}

bool MainWindow::isViewerActive() const {
  return stack_ != nullptr && stack_->get_visible_child_name() == "viewer";
}

void MainWindow::onDocumentOpened(bool ok,
                                  std::vector<core::PageSizePt> pageSizes) {
  if (!ok || pageSizes.empty()) {
    pdfView_->cancelActiveStroke();
    annotations_.clear();
    documentState_.clear();
    navBox_->set_visible(false);
    zoomMenuButton_->set_visible(false);
    updateAnnotationUi();
    updateZoomUi();
    adw_window_title_set_subtitle(titleWidget_, "");
    adw_status_page_set_description(
        errorPage_,
        "The selected file is unreadable, empty, or password-protected.");
    stack_->set_visible_child("error");
    return;
  }

  documentState_.setPages(std::move(pageSizes));
  adw_window_title_set_subtitle(titleWidget_, "");
  zoomMenuButton_->set_visible(true);
  navBox_->set_visible(true);
  updateNavigationUi();
  stack_->set_visible_child("viewer");
  pdfView_->updateContentSize();
  updateZoomUi();
  resetScrollPosition();
  pdfView_->requestCurrentRender();
  pdfView_->queue_draw();
}

void MainWindow::onPageRendered() {
  pdfView_->queue_draw();
}

bool MainWindow::onKeyPressed(guint keyval,
                              guint keycode,
                              Gdk::ModifierType state) {
  (void)keycode;

  const auto visible = stack_->get_visible_child_name();
  if (visible != "viewer" && visible != "error") {
    return false;
  }

  const bool hasCtrl =
      (state & Gdk::ModifierType::CONTROL_MASK) != Gdk::ModifierType{};
  const bool hasShift =
      (state & Gdk::ModifierType::SHIFT_MASK) != Gdk::ModifierType{};
  const bool hasAlt =
      (state & Gdk::ModifierType::ALT_MASK) != Gdk::ModifierType{};
  const bool hasSuper =
      (state & Gdk::ModifierType::SUPER_MASK) != Gdk::ModifierType{};

  if (visible == "viewer" && hasCtrl && !hasAlt && !hasSuper) {
    if (keyval == GDK_KEY_z || keyval == GDK_KEY_Z) {
      if (hasShift) {
        redo();
      } else {
        undo();
      }
      return true;
    }
    if ((keyval == GDK_KEY_y || keyval == GDK_KEY_Y) && !hasShift) {
      redo();
      return true;
    }
    if (keyval == GDK_KEY_plus || keyval == GDK_KEY_equal ||
        keyval == GDK_KEY_KP_Add) {
      zoomIn();
      return true;
    }
    if (keyval == GDK_KEY_minus || keyval == GDK_KEY_underscore ||
        keyval == GDK_KEY_KP_Subtract) {
      zoomOut();
      return true;
    }
    if ((keyval == GDK_KEY_0 || keyval == GDK_KEY_KP_0) && !hasShift) {
      setZoomMode(pdf::ZoomMode::FitPage);
      return true;
    }
    if ((keyval == GDK_KEY_1 || keyval == GDK_KEY_KP_1) && !hasShift) {
      setZoomMode(pdf::ZoomMode::FitWidth);
      return true;
    }
  }

  if (hasCtrl || hasSuper) {
    return false;
  }

  if (keyval == GDK_KEY_Escape || (keyval == GDK_KEY_Left && hasAlt)) {
    showLibrary();
    return true;
  }

  if (hasAlt) {
    return false;
  }

  if (visible != "viewer") {
    return false;
  }

  switch (keyval) {
    case GDK_KEY_Right:
    case GDK_KEY_Page_Down:
      goNextPage();
      return true;
    case GDK_KEY_Left:
    case GDK_KEY_Page_Up:
      goPrevPage();
      return true;
    default:
      return false;
  }
}

}  // namespace sheetah::ui
