#pragma once
#include <array>
#include <cmath>
#include <optional>

namespace aura {
// MetalKit drawable sizes are physical pixels. Always start from UIKit's
// logical bounds, never an earlier drawable size already multiplied by scale.
inline std::optional<std::array<double,2>> ios_drawable_resolution(
        double width, double height, double backing_scale, double render_scale) noexcept {
    if (!std::isfinite(width) || !std::isfinite(height) ||
        !std::isfinite(backing_scale) || !std::isfinite(render_scale) ||
        width <= 0 || height <= 0 || backing_scale <= 0 ||
        render_scale < .5 || render_scale > 1.0) return std::nullopt;
    const auto x = std::round(width * backing_scale * render_scale);
    const auto y = std::round(height * backing_scale * render_scale);
    if (!std::isfinite(x) || !std::isfinite(y)) return std::nullopt;
    return std::array<double,2>{x < 1.0 ? 1.0 : x, y < 1.0 ? 1.0 : y};
}
}
