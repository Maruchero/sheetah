# Sheetah — Development Plan & Roadmap

---

## Part 1: Development Details

### 1. Vision & Engineering Priority
**Sheetah** is a free, open-source, lightweight Linux application for musicians (especially organists and instrumentalists whose hands and feet are busy) to view, annotate, and organize PDF sheet music, with hands-free webcam facial-gesture page turning.

**Top engineering priority:** A smooth, glitch-free, always-working experience suitable for practice and live performance—no stuttery page turns, dropped strokes, or unexpected crashes.

### 2. License
* **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](../LICENSE).
* Required for compatibility with `poppler-glib` (GPL-licensed) and aligned with Sheetah's goal of remaining free and open-source.
* New source files should include standard SPDX headers (`// SPDX-License-Identifier: GPL-3.0-or-later`).

### 3. Target Platform & Workflow
* **Target OS:** Linux only for now, developed and tested natively on **Ubuntu 24.04 LTS (GNOME on Wayland)**.
* **Daily Development Workflow:** Native builds directly on the host machine (no Docker devcontainer for GUI development, avoiding Wayland socket, GPU, stylus, and webcam passthrough issues).
* **Clean-Room Verification & Distribution (later):** Containerized CI builds/unit tests for `core/` and **Flatpak** (`org.gnome.Platform`) for cross-distro Linux releases.

### 4. Tech Stack
* **Language:** Modern **C++** (`C++20`).
* **Build System:** **CMake** + **Ninja** with `CMakePresets.json` (`debug` with sanitizers, `release`) and `compile_commands.json` exported for `clangd`.
* **UI Toolkit:** **GTK4** via **`gtkmm-4.0`** (type-safe C++ bindings) combined with **`libadwaita`** (thin C/RAII integration for modern GNOME theming, automatic light/dark mode, headerbars, and future dialogs/toasts/split views).
* **PDF Rendering:** **`poppler-glib`** (rendered to Cairo/GTK surfaces).
* **Configuration:** **YAML** via **`yaml-cpp`** (default template in `data/default_config.yaml`).
* **Future Computer Vision Stack (v0.4):** C++ **OpenCV** + **MediaPipe / ONNX Runtime** running on a dedicated worker thread.

### 5. Architecture & Glitch-Free Rules
```text
sheetah/
├── CMakeLists.txt
├── CMakePresets.json
├── src/
│   ├── main.cpp
│   ├── core/          # Pure C++ (no GTK/libadwaita headers): document, strokes, undo/redo, page state
│   └── ui/            # gtkmm-4.0 + libadwaita: window, headerbar, PDF + annotation canvas
└── tests/             # Headless terminal/CI unit tests for core/ (no GUI required)
```

1. **Strict `core/` vs. `ui/` separation:** `core/` holds all application data and logic in plain C++ (strokes, pages, undo/redo, later saving and gesture state). `ui/` only handles input events and rendering, and triggers abstract actions (`nextPage()`, `prevPage()`) that webcam gestures can call later too.
2. **Asynchronous PDF rendering & pre-caching:** Never rasterize PDF pages on the UI thread. Render pages on a background worker thread and pre-cache adjacent pages (`current - 1`, `current + 1`) so page turns are instantaneous.
3. **Separate PDF & ink layers:** Keep the cached PDF page bitmap separate from the active stroke layer so drawing remains responsive at full display refresh rate.
4. **Sanitizers from day one:** Enable `-fsanitize=address,undefined` in debug builds so memory and lifetime bugs fail loudly during development.
5. **Safe persistence (when saving is added):** Use atomic writes (write to temp file, flush, rename) so a crash or power loss never corrupts a score.

---

## Part 2: Version Requirements

### v0.1 — Minimal PDF Viewer & Mouse Annotation (Foundation)
**Goal:** A rock-solid, clean minimal app that opens a PDF and lets you draw/erase notes with a mouse on a single page.

* **PDF Opening & Viewing:**
  * Open a PDF via native file chooser dialog (`Gtk::FileDialog`) or command-line argument.
  * **Single-page view** automatically fitted to the window (no zoom controls yet).
  * Crisp rendering on Wayland HiDPI displays.
* **Page Navigation:**
  * Next / Previous page buttons and keyboard shortcuts (`Page_Down` / `Page_Up`, arrow keys).
  * Page counter indicator (e.g., `Page 2 / 8`).
  * Background PDF rendering and adjacent-page pre-caching for instant page turns.
* **Mouse-Only Freehand Annotation:**
  * Left-click drag draws smooth freehand strokes (single pen color & width).
  * Eraser tool toggle (stroke or area erase).
  * Undo / Redo for strokes in the current session.
  * *(No stylus pressure, no touch gestures, no zoom, and no file saving yet.)*
* **Minimal Modern UI:**
  * Clean `libadwaita` + `gtkmm-4.0` window maximizing sheet music space.
  * Minimal headerbar controls: Open, Prev/Next + Page Counter, Pen/Eraser toggle, Undo/Redo.

---

### v0.2 — Convertible Laptop Support (Stylus, Touch & Visualization)
**Goal:** Make Sheetah genuinely usable with a digital pen on a 2-in-1 convertible laptop.

* **Stylus / Pen Input (`GtkGestureStylus`):**
  * Low-latency handwriting with pressure sensitivity and tilt support.
  * Automatic eraser-end detection (if supported by the stylus) alongside the eraser toggle.
* **Touch & Palm Rejection:**
  * Clean separation between **stylus** (draws) and **finger touch** (pans, swipes to turn pages, pinch-to-zoom) so resting a palm on the screen never draws stray marks.
* **Visualization & Themes:**
  * Zoom in/out, fit-to-width, and fit-to-page modes.
  * Page rotation.
  * Multi-page layout option (e.g., 2-page spread for wide/landscape screens).
  * App themes (system / light / dark UI) and optional dark/inverted score mode for low-light performance venues.

---

### v0.3 — Annotation Persistence & Crash Recovery
**Goal:** Safely save handwritten notes across sessions without risking data loss.

* **File Saving & Loading:**
  * Define and implement annotation storage format (sidecar project format and/or exporting annotations embedded into PDF).
  * Save / Save As / open with existing annotations restored.
* **Reliability & Recovery:**
  * Atomic file writes.
  * Periodic auto-save and restore-unsaved-changes prompt after an unexpected crash or power loss.

---

### v0.4 — Hands-Free Facial-Gesture Page Turning
**Goal:** Turn pages reliably via webcam while hands and feet are busy playing.

* **Facial Gesture Engine:**
  * Background C++ webcam + MediaPipe/ONNX worker detecting **smiles** and **winks** (avoiding involuntary blinks).
  * Direct in-app triggers (`nextPage()` / `prevPage()`), working natively on Wayland without global keystroke injection workarounds.
* **Gesture Options & Calibration (`AdwPreferencesDialog`):**
  * Map gestures to actions (e.g., right wink / smile → next page, left wink → previous page).
  * Configurable cooldown timer (e.g., 1.0–1.5 s to prevent double page turns), sensitivity thresholds, camera selection, and live test preview.

---

### v0.5 — Music Library, Metadata & Setlists
**Goal:** Organize scores for practice, concerts, and church services.

* **Metadata Support:** Title, composer, instrument/registration notes, tags.
* **Custom Ordering & Setlists:** Create ordered playlists/setlists and jump cleanly between pieces during a performance.
* **Library Browser:** Adaptive sidebar (`AdwNavigationSplitView`) with search and filtering.

---

### Future / Polish & Distribution
* **Expanded Annotation Tools:** Multiple pen colors, thickness presets, highlighters, and musical stamps (clefs, accidentals, dynamics, fermatas, codas).
* **Packaging & Automation:** GitHub Actions CI for `core/` tests and Flatpak (`org.gnome.Platform`) packaging for easy cross-distro distribution.
* **Cross-Platform Evaluation:** Evaluate Windows/macOS support only after the Linux experience is mature and stable.
