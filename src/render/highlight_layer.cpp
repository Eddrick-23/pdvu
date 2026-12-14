#include "highlight_layer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include "utils/geometry.h"
#include "utils/tempfile.h"

namespace pdf {
Tempfile render_highlight_layer(const geometry::PixelSize& displayed_specs,
                                const std::vector<geometry::RasterQuad>& quads) {
  using RGBA = std::array<uint8_t, 4>;
  static constexpr RGBA yellow{255, 255, 0, 100};
  // create an empty image buffer same size as target page
  const auto pixel_count = static_cast<std::size_t>(displayed_specs.width) *
                           static_cast<std::size_t>(displayed_specs.height);

  Tempfile overlay(pixel_count * sizeof(RGBA));

  auto* data = static_cast<RGBA*>(overlay.data());
  const std::span canvas(data, pixel_count);

  for (const auto& [upper_left, upper_right, lower_left, lower_right] : quads) {
    const auto [min_x, max_x] = std::minmax({
        upper_left.x,
        upper_right.x,
        lower_left.x,
        lower_right.x,
    });
    const auto [min_y, max_y] = std::minmax({
        upper_left.y,
        upper_right.y,
        lower_left.y,
        lower_right.y,
    });

    const int x0 = std::clamp(static_cast<int>(std::floor(min_x)), 0, displayed_specs.width);
    const int y0 = std::clamp(static_cast<int>(std::floor(min_y)), 0, displayed_specs.height);
    const int x1 = std::clamp(static_cast<int>(std::ceil(max_x)), 0, displayed_specs.width);
    const int y1 = std::clamp(static_cast<int>(std::ceil(max_y)), 0, displayed_specs.height);

    if (x0 >= x1 || y0 >= y1) {
      continue;
    }

    for (int row = y0; row < y1; ++row) {
      const std::size_t offset =
          (static_cast<std::size_t>(row) * static_cast<std::size_t>(displayed_specs.width)) +
          static_cast<std::size_t>(x0);
      const auto count = static_cast<std::size_t>(x1 - x0);
      std::ranges::fill(canvas.subspan(offset, count), yellow);
    }
  }

  return overlay;
}

}  // namespace pdf
