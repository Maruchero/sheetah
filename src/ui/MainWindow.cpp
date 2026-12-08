// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/MainWindow.hpp"

#include <string>

namespace sheetah::ui {

MainWindow::MainWindow(Gtk::Application& app,
                       const std::filesystem::path& configPath,
                       const core::AppConfig& config,
                       const core::LibraryScanResult& scanResult) {
  GtkWidget* win = adw_application_window_new(GTK_APPLICATION(app.gobj()));
  window_ = ADW_APPLICATION_WINDOW(win);
  gtk_window_set_default_size(GTK_WINDOW(window_), 1000, 700);

  g_signal_connect_swapped(window_, "destroy",
                           G_CALLBACK(&MainWindow::onWindowDestroyed), this);

  GtkWidget* toolbarView = adw_toolbar_view_new();
  GtkWidget* headerBar = adw_header_bar_new();
  GtkWidget* titleWidget =
      adw_window_title_new("Sheetah", config.scoresPath.string().c_str());
  adw_header_bar_set_title_widget(ADW_HEADER_BAR(headerBar), titleWidget);
  adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbarView), headerBar);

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
          "Checked: " + config.scoresPath.string() +
          "\nConfig file: " + configPath.string();
      adw_status_page_set_description(ADW_STATUS_PAGE(status),
                                      description.c_str());
    } else {
      adw_status_page_set_title(ADW_STATUS_PAGE(status), "No PDF files found");
      const std::string description =
          "No .pdf files were found in " + config.scoresPath.string();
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

    const std::size_t count = scanResult.entries.size();
    const std::string countText =
        std::to_string(count) + (count == 1 ? " PDF file" : " PDF files");
    auto* countLabel = Gtk::make_managed<Gtk::Label>(countText);
    countLabel->set_xalign(0.0f);
    countLabel->add_css_class("dim-label");
    container->append(*countLabel);

    auto* listBox = Gtk::make_managed<Gtk::ListBox>();
    listBox->set_selection_mode(Gtk::SelectionMode::SINGLE);
    listBox->add_css_class("boxed-list");

    for (const auto& entry : scanResult.entries) {
      auto* label = Gtk::make_managed<Gtk::Label>();
      label->set_text(entry.fileName);
      label->set_xalign(0.0f);
      label->set_ellipsize(Pango::EllipsizeMode::MIDDLE);
      label->set_margin_top(12);
      label->set_margin_bottom(12);
      label->set_margin_start(16);
      label->set_margin_end(16);

      auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
      row->set_child(*label);
      listBox->append(*row);
    }

    container->append(*listBox);
    adw_clamp_set_child(ADW_CLAMP(clamp), GTK_WIDGET(container->gobj()));
  }

  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled->gobj()), clamp);
  adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbarView),
                               GTK_WIDGET(scrolled->gobj()));
  adw_application_window_set_content(window_, toolbarView);
}

MainWindow::~MainWindow() {
  if (window_ != nullptr) {
    gtk_window_destroy(GTK_WINDOW(window_));
    window_ = nullptr;
  }
}

void MainWindow::present() {
  if (window_ != nullptr) {
    gtk_window_present(GTK_WINDOW(window_));
  }
}

void MainWindow::onWindowDestroyed(MainWindow* self) {
  self->window_ = nullptr;
}

}  // namespace sheetah::ui
