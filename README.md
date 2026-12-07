# Sheetah 🐆

A lightweight and easy-to-use application for sheet music, with handwritten annotation and gesture-triggered page-turning support.

## Description

This application is designed to solve a specific problem: there is currently no good, free and open-source application for Linux that allows users to organize, view and annotate sheet music. Plus, no one is focusing on gesture-triggered page-turning support, which is a very useful feature for musicians (I'm an organist; my hands and feet are always busy).

## Tech Stack & Target Platform

* **Platform:** Linux (developed and tested on Ubuntu 24.04 LTS / GNOME Wayland)
* **Language & Build:** C++20, CMake, Ninja
* **UI & Rendering:** GTK4 (`gtkmm-4.0` + `libadwaita`) and `poppler-glib`

## Status

In active development (targeting v0.1). See [docs/ROADMAP.md](docs/ROADMAP.md) for the full versioned plan and development details.

Roadmap:

- [ ] PDF sheet music visualization
- [ ] Handwritten annotation support
- [ ] File saving support
- [ ] Gesture-triggered page-turning support (smile and wink)
- [ ] Themes
- [ ] Visualization options (number of pages, auto zoom, rotation, etc.)
- [ ] Restore unsaved changes
- [ ] Gesture options
- [ ] Sheet music metadata support (title, composer, etc.)
- [ ] Custom sheet music ordering

## Contributing

If you notice any bugs or have any suggestions, please open an issue.

I'm accepting contributions, pull requests or feedback to help improve the project.

## License

Licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`). See [LICENSE](LICENSE) for details.
