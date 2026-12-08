// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace sheetah::core {

/// Represents a single PDF file discovered in the scores directory.
struct ScoreEntry {
  std::string fileName;
  std::filesystem::path filePath;
};

/// Result of scanning the configured scores directory.
struct LibraryScanResult {
  bool directoryExists = false;
  std::vector<ScoreEntry> entries;
};

/// Scans directory for '.pdf' files (case-insensitive) sorted by filename.
[[nodiscard]] LibraryScanResult scanScoresDirectory(
    const std::filesystem::path& directory);

}  // namespace sheetah::core
