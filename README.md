# Sheetah 🐆

A lightweight and easy-to-use application for sheet music, with handwritten annotation and gesture-triggered page-turning support.

## Description

This application is designed to solve a specific problem: there is currently no good, free and open-source application for Linux that allows users to organize, view and annotate sheet music. Plus, no one is focusing on gesture-triggered page-turning support, which is a very useful feature for musicians (I'm an organist; my hands and feet are always busy).

## Tech Stack & Target Platform

* **Platform:** Linux (developed and tested on Ubuntu 24.04 LTS / GNOME Wayland)
* **Language & Build:** C++20, CMake, Ninja
* **UI & Rendering:** GTK4 (`gtkmm-4.0` + `libadwaita`) and `poppler-glib`
* **Configuration:** YAML (`yaml-cpp`)

## Building

### Prerequisites (Ubuntu 24.04 LTS)

Install the build toolchain and development libraries (tested with GCC 13.3.0, `gtkmm-4.0` 4.10.0, `libadwaita-1` 1.5.0, `poppler-glib` 24.02.0, and `yaml-cpp` 0.8.0):

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build pkg-config \
  libgtkmm-4.0-dev libadwaita-1-dev libpoppler-glib-dev libyaml-cpp-dev
```

*(Optional: install `clangd` for editor/IDE autocompletion via `build/debug/compile_commands.json`.)*

### Configure, Build, and Run

**Debug (with AddressSanitizer & UndefinedBehaviorSanitizer):**

```bash
cmake --preset debug
cmake --build --preset debug
LSAN_OPTIONS=suppressions=lsan.supp ./build/debug/sheetah
```

`lsan.supp` suppresses known one-time allocations inside GTK4, `libadwaita`, and system font/graphics libraries while keeping leak checks active for Sheetah's own code.

**Release:**

```bash
cmake --preset release
cmake --build --preset release
./build/release/sheetah
```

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
