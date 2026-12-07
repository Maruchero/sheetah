// SPDX-License-Identifier: GPL-3.0-or-later

#include <adwaita.h>
#include <gtkmm.h>
#include <poppler.h>

int main(int argc, char* argv[]) {
  // Verify poppler-glib links cleanly; used in later steps for PDF rendering.
  (void)poppler_get_version();

  auto app = Gtk::Application::create("io.github.maruchero.Sheetah");

  app->signal_startup().connect(
      []() {
        adw_init();
      },
      /*after=*/true);

  app->signal_activate().connect([&app]() {
    if (GtkWindow* active =
            gtk_application_get_active_window(GTK_APPLICATION(app->gobj()))) {
      gtk_window_present(active);
      return;
    }

    GtkWidget* window = adw_application_window_new(GTK_APPLICATION(app->gobj()));
    gtk_window_set_title(GTK_WINDOW(window), "Sheetah");
    gtk_window_set_default_size(GTK_WINDOW(window), 800, 600);

    GtkWidget* toolbar_view = adw_toolbar_view_new();
    GtkWidget* header_bar = adw_header_bar_new();
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), header_bar);

    auto* content = Gtk::make_managed<Gtk::Box>();
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar_view),
                                 GTK_WIDGET(content->gobj()));
    adw_application_window_set_content(ADW_APPLICATION_WINDOW(window),
                                       toolbar_view);

    gtk_window_present(GTK_WINDOW(window));
  });

  return app->run(argc, argv);
}
