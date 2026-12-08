// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/ScoreLibrary.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <system_error>

namespace sheetah::core {

namespace {

bool hasPdfExtension(const std::filesystem::path& path) {
  const std::string ext = path.extension().string();
  if (ext.size() != 4) {
    return false;
  }
  return ext[0] == '.' &&
         std::tolower(static_cast<unsigned char>(ext[1])) == 'p' &&
         std::tolower(static_cast<unsigned char>(ext[2])) == 'd' &&
         std::tolower(static_cast<unsigned char>(ext[3])) == 'f';
}

bool caseInsensitiveLess(std::string_view lhs, std::string_view rhs) {
  const std::size_t minLen = std::min(lhs.size(), rhs.size());
  for (std::size_t i = 0; i < minLen; ++i) {
    const unsigned char a =
        static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(lhs[i])));
    const unsigned char b =
        static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(rhs[i])));
    if (a != b) {
      return a < b;
    }
  }
  return lhs.size() < rhs.size();
}

}  // namespace

LibraryScanResult scanScoresDirectory(const std::filesystem::path& directory) {
  LibraryScanResult result;
  std::error_code ec;

  if (!std::filesystem::exists(directory, ec) ||
      !std::filesystem::is_directory(directory, ec)) {
    return result;
  }

  result.directoryExists = true;
  const auto options = std::filesystem::directory_options::follow_directory_symlink |
                       std::filesystem::directory_options::skip_permission_denied;

  for (std::filesystem::directory_iterator it(directory, options, ec);
       !ec && it != std::filesystem::directory_iterator();
       it.increment(ec)) {
    std::error_code entryEc;
    if (!it->is_regular_file(entryEc) || entryEc) {
      continue;
    }

    const std::filesystem::path& path = it->path();
    if (!hasPdfExtension(path)) {
      continue;
    }

    result.entries.push_back(ScoreEntry{
        .fileName = path.filename().string(),
        .filePath = path,
    });
  }

  std::sort(result.entries.begin(), result.entries.end(),
            [](const ScoreEntry& a, const ScoreEntry& b) {
              return caseInsensitiveLess(a.fileName, b.fileName);
            });

  return result;
}

}  // namespace sheetah::core
