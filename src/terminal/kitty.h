#pragma once

#include <string>
#include <string_view>

#include "utils/geometry.h"

namespace kitty {

enum class transmission {
  tempfile,
  shm,
};

std::string get_image_sequence(const std::string& filepath, int img_id,
                               const geometry::PixelSize& img_dimensions,
                               const geometry::PixelSize& offsets,
                               const geometry::PixelSize& crop_dimensions,
                               transmission transmission_medium, bool transmit, int target_cols = 0,
                               int target_rows = 0);

constexpr std::string_view delete_image_placement() noexcept {
  return "\x1b_Ga=d\x1b\\";  // deletes all visible placements
}

std::string get_dim_layer(int term_width, int term_height);
std::string clear_dim_layer();
}  // namespace kitty
