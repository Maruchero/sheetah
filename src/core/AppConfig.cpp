// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/AppConfig.hpp"
#include "core/DefaultConfig.hpp"

#include <yaml-cpp/yaml.h>

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>

namespace sheetah::core {

namespace {

bool isEnvNameStart(char ch) noexcept {
  return std::isalpha(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

bool isEnvNameChar(char ch) noexcept {
  return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_';
}

std::optional<std::string> lookupEnv(const std::string& name) {
  const char* val = std::getenv(name.c_str());
  if (val == nullptr) {
    return std::nullopt;
  }
  return std::string(val);
}

void writeDefaultConfigFile(const std::filesystem::path& configPath) {
  std::error_code ec;
  if (configPath.has_parent_path()) {
    std::filesystem::create_directories(configPath.parent_path(), ec);
    if (ec) {
      return;
    }
  }

  std::ofstream out(configPath);
  if (!out) {
    return;
  }
  out << kDefaultConfigYaml;
}

AppConfig parseConfigNode(const YAML::Node& root) {
  AppConfig config{
      .scoresPath = expandPath("$HOME/Music"),
  };

  if (!root || !root.IsMap()) {
    return config;
  }

  if (const YAML::Node library = root["library"]; library && library.IsMap()) {
    if (const YAML::Node scores = library["scores_path"];
        scores && scores.IsScalar()) {
      const std::string raw = scores.as<std::string>();
      if (!raw.empty()) {
        config.scoresPath = expandPath(raw);
      }
    }
  }

  return config;
}

}  // namespace

std::filesystem::path defaultConfigPath() {
  if (const auto xdgConfig = lookupEnv("XDG_CONFIG_HOME");
      xdgConfig && !xdgConfig->empty()) {
    return std::filesystem::path(*xdgConfig) / "sheetah" / "config.yaml";
  }

  if (const auto home = lookupEnv("HOME"); home && !home->empty()) {
    return std::filesystem::path(*home) / ".config" / "sheetah" / "config.yaml";
  }

  return std::filesystem::path("sheetah.yaml");
}

std::filesystem::path expandPath(std::string_view rawPath) {
  std::string input(rawPath);

  if (const auto home = lookupEnv("HOME"); home && !home->empty()) {
    if (input == "~") {
      return std::filesystem::path(*home);
    }
    if (input.rfind("~/", 0) == 0) {
      input.replace(0, 1, *home);
    }
  }

  std::string expanded;
  expanded.reserve(input.size());

  for (std::size_t i = 0; i < input.size();) {
    if (input[i] != '$') {
      expanded.push_back(input[i]);
      ++i;
      continue;
    }

    if (i + 1 < input.size() && input[i + 1] == '{') {
      const std::size_t closePos = input.find('}', i + 2);
      if (closePos != std::string::npos && closePos > i + 2) {
        const std::string varName = input.substr(i + 2, closePos - (i + 2));
        bool valid = isEnvNameStart(varName[0]);
        for (std::size_t j = 1; valid && j < varName.size(); ++j) {
          valid = isEnvNameChar(varName[j]);
        }
        if (valid) {
          if (const auto value = lookupEnv(varName)) {
            expanded.append(*value);
            i = closePos + 1;
            continue;
          }
        }
      }
    } else if (i + 1 < input.size() && isEnvNameStart(input[i + 1])) {
      std::size_t end = i + 2;
      while (end < input.size() && isEnvNameChar(input[end])) {
        ++end;
      }
      const std::string varName = input.substr(i + 1, end - (i + 1));
      if (const auto value = lookupEnv(varName)) {
        expanded.append(*value);
        i = end;
        continue;
      }
    }

    expanded.push_back('$');
    ++i;
  }

  return std::filesystem::path(expanded);
}

AppConfig loadOrCreateConfig(const std::filesystem::path& configPath) {
  std::error_code ec;
  if (!std::filesystem::exists(configPath, ec)) {
    writeDefaultConfigFile(configPath);
    try {
      return parseConfigNode(YAML::Load(std::string(kDefaultConfigYaml)));
    } catch (const YAML::Exception&) {
      return AppConfig{.scoresPath = expandPath("$HOME/Music")};
    }
  }

  try {
    return parseConfigNode(YAML::LoadFile(configPath.string()));
  } catch (const YAML::Exception&) {
    return AppConfig{.scoresPath = expandPath("$HOME/Music")};
  }
}

}  // namespace sheetah::core
