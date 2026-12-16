#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <variant>

#include "render/highlight_layer.h"
#include "utils/tempfile.h"

namespace {
TEST(HighlightLayer, EmptyInputProducesTransparentRgbaImage) {
  const auto layer =
      pdf::render_highlight_layer({.width = 4, .height = 3}, {}, pdvu::Transmission::tempfile);
  constexpr std::size_t pixel_count = 12;
  constexpr std::size_t bytes_per_pixel = 4;

  ASSERT_EQ(std::filesystem::file_size(std::get<Tempfile>(layer).path()),
            pixel_count * bytes_per_pixel);

  const auto* bytes = static_cast<const unsigned char*>(std::get<Tempfile>(layer).data());
  for (std::size_t pixel = 0; pixel < pixel_count; ++pixel) {
    EXPECT_EQ(bytes[pixel * bytes_per_pixel + 3], 0) << "Pixel " << pixel;
  }
}

TEST(HighlightLayer, RectanglePaintsOnlyExpectedRegion) {
  const geometry::RasterQuad rectangle{
      .upper_left = {.x = 2.0F, .y = 1.0F},
      .upper_right = {.x = 5.0F, .y = 1.0F},
      .lower_left = {.x = 2.0F, .y = 4.0F},
      .lower_right = {.x = 5.0F, .y = 4.0F},
  };
  const auto layer = pdf::render_highlight_layer(
      {.width = 8, .height = 6}, {rectangle}, pdvu::Transmission::tempfile);
  const auto* bytes = static_cast<const unsigned char*>(std::get<Tempfile>(layer).data());

  for (std::size_t y = 0; y < 6; ++y) {
    for (std::size_t x = 0; x < 8; ++x) {
      const auto alpha = bytes[(y * 8 + x) * 4 + 3];
      if (x >= 2 && x < 5 && y >= 1 && y < 4) {
        EXPECT_GT(alpha, 0) << "Pixel (" << x << ", " << y << ")";
      } else {
        EXPECT_EQ(alpha, 0) << "Pixel (" << x << ", " << y << ")";
      }
    }
  }
}

}  // namespace
