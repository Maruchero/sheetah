// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <adwaita.h>
#include <gtkmm.h>

#include <filesystem>

#include "core/AppConfig.hpp"
#include "core/ScoreLibrary.hpp"

namespace sheetah::ui {

/// Main application window displaying available PDF scores from the configured folder.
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

  AdwApplicationWindow* window_ = nullptr;
};

}  // namespace sheetah::ui
