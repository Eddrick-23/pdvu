#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <variant>

#include "render/highlight_layer.h"
#include "utils/shm.h"
#include "utils/tempfile.h"

namespace {
class HighlightLayer : public testing::TestWithParam<pdvu::Transmission> {};

TEST_P(HighlightLayer, EmptyInputProducesTransparentRgbaImage) {
  const auto layer = pdf::render_highlight_layer({.width = 4, .height = 3}, {}, GetParam());
  constexpr std::size_t pixel_count = 12;
  constexpr std::size_t bytes_per_pixel = 4;

  ASSERT_EQ(std::holds_alternative<SharedMemory>(layer), GetParam() == pdvu::Transmission::shm);
  if (const auto* tempfile = std::get_if<Tempfile>(&layer)) {
    ASSERT_EQ(std::filesystem::file_size(tempfile->path()), pixel_count * bytes_per_pixel);
  } else {
    ASSERT_EQ(std::get<SharedMemory>(layer).size(), pixel_count * bytes_per_pixel);
  }

  const auto* bytes = static_cast<const unsigned char*>(
      std::visit([](const auto& buffer) { return buffer.data(); }, layer));
  for (std::size_t pixel = 0; pixel < pixel_count; ++pixel) {
    EXPECT_EQ(bytes[pixel * bytes_per_pixel + 3], 0) << "Pixel " << pixel;
  }
}

TEST_P(HighlightLayer, RectanglePaintsOnlyExpectedRegion) {
  const geometry::RasterQuad rectangle{
      .upper_left = {.x = 2.0F, .y = 1.0F},
      .upper_right = {.x = 5.0F, .y = 1.0F},
      .lower_left = {.x = 2.0F, .y = 4.0F},
      .lower_right = {.x = 5.0F, .y = 4.0F},
  };
  const auto layer =
      pdf::render_highlight_layer({.width = 8, .height = 6}, {rectangle}, GetParam());
  const auto* bytes = static_cast<const unsigned char*>(
      std::visit([](const auto& buffer) { return buffer.data(); }, layer));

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

INSTANTIATE_TEST_SUITE_P(
    Transmission, HighlightLayer,
    testing::Values(pdvu::Transmission::tempfile, pdvu::Transmission::shm),
    [](const testing::TestParamInfo<pdvu::Transmission>& info) {
      return info.param == pdvu::Transmission::shm ? "Shm" : "Tempfile";
    });

}  // namespace
