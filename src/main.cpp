// SPDX-License-Identifier: GPL-3.0-or-later

#include <adwaita.h>
#include <gtkmm.h>
#include <poppler.h>

#include <memory>

#include "core/AppConfig.hpp"
#include "core/ScoreLibrary.hpp"
#include "ui/MainWindow.hpp"

int main(int argc, char* argv[]) {
  // Keep poppler-glib linked for the upcoming PDF viewer step.
  (void)poppler_get_version();

  auto app = Gtk::Application::create("io.github.maruchero.Sheetah");
  std::unique_ptr<sheetah::ui::MainWindow> mainWindow;

  app->signal_startup().connect(
      []() {
        adw_init();
      },
      /*after=*/true);

  app->signal_activate().connect([&app, &mainWindow]() {
    if (GtkWindow* active =
            gtk_application_get_active_window(GTK_APPLICATION(app->gobj()))) {
      gtk_window_present(active);
      return;
    }

    const auto configPath = sheetah::core::defaultConfigPath();
    const auto config = sheetah::core::loadOrCreateConfig(configPath);
    const auto scanResult =
        sheetah::core::scanScoresDirectory(config.scoresPath);

    mainWindow = std::make_unique<sheetah::ui::MainWindow>(
        *app, configPath, config, scanResult);
    mainWindow->present();
  });

  return app->run(argc, argv);
}
