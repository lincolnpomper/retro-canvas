#pragma once
#include <algorithm>
#include <cmath>

namespace retro_canvas::windows::workshop {
// The canvas is 320×240 logical pixels. Choose a whole-number enlargement so
// sampling remains pixel-aligned; narrow layouts keep the minimum 1× size.
inline int previewScale(double availableWidth) {
    if (!std::isfinite(availableWidth) || availableWidth < 320.0)
        return 1;
    return static_cast<int>(std::min(1024.0, std::floor(availableWidth / 320.0)));
}
} // namespace retro_canvas::windows::workshop
