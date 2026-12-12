#pragma once

#include <format>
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

std::string get_highlight_sqeuence(const std::string& filepath, int img_id,
                                   const geometry::PixelSize& img_dimensions,
                                   const geometry::PixelSize& offsets,
                                   const geometry::PixelSize& crop_dimensions,
                                   transmission transmission_medium, bool transmit,
                                   int target_cols = 0, int target_rows = 0);

/**
 * @brief Generates a sequence to delete all image placements.
 */
constexpr std::string_view delete_image_placement() noexcept {
  return "\x1b_Ga=d\x1b\\";  // deletes all visible placements
}

/**
 * @brief Generates a sequence to hide a specific image id, cached for fast redisplay.
 */
inline std::string delete_image(int img_id) {
  return std::format("\x1b_Ga=d,d=I,i={},q=2;\x1b\\", img_id);
}

/**
 * @brief Generates a sequence to delete a specific image id.
 */
inline std::string hide_image_placement(int img_id) {
  return std::format("\x1b_Ga=d,d=i,i={},q=2;\x1b\\", img_id);
}

std::string get_dim_layer(int term_width, int term_height);
std::string clear_dim_layer();
}  // namespace kitty
