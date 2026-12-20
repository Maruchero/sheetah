// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace sheetah::core {

/// 2D point in PDF point coordinates (1 pt = 1/72 inch, origin at page top-left).
struct PointPt {
  double x = 0.0;
  double y = 0.0;
};

/// Page dimensions in PDF points (1 pt = 1/72 inch).
struct PageSizePt {
  double width = 0.0;
  double height = 0.0;

  [[nodiscard]] bool isValid() const noexcept {
    return width > 0.0 && height > 0.0;
  }
};

}  // namespace sheetah::core
