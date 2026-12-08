// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <filesystem>
#include <string_view>

namespace sheetah::core {

/// Application configuration loaded from the user's YAML config file.
struct AppConfig {
  std::filesystem::path scoresPath;
};

/// Returns the default XDG config file path (~/.config/sheetah/config.yaml).
[[nodiscard]] std::filesystem::path defaultConfigPath();

/// Expands leading '~' (via HOME) and any '$VAR' / '${VAR}' environment variables.
[[nodiscard]] std::filesystem::path expandPath(std::string_view rawPath);

/// Loads YAML config from configPath, writing the default template if missing.
[[nodiscard]] AppConfig loadOrCreateConfig(const std::filesystem::path& configPath);

}  // namespace sheetah::core
