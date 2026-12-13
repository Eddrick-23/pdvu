#include "kitty.h"

#include <format>
#include <string>

#include "kitty_internal.h"
#include "utils/geometry.h"

namespace kitty {
static constexpr int32_t DIM_LAYER_Z = INT32_MIN / 2 - 1;
static constexpr int32_t HIGHLIGHT_Z = INT32_MIN / 2 - 2;
static constexpr int32_t IMAGE_Z = INT32_MIN / 2 - 3;

std::string get_image_sequence(const std::string& filepath, int img_id,
                               const geometry::PixelSize& img_dimensions,
                               const geometry::PixelSize& offsets,
                               const geometry::PixelSize& crop_dimensions,
                               transmission transmission_medium, bool transmit, int target_cols,
                               int target_rows) {
  // z-index below INT32_MIN / 2 to render under background colours
  // This allows rendering text over the image for overlays
  return detail::build_kitty_sequence(filepath,
                                      img_id,
                                      img_dimensions,
                                      offsets,
                                      crop_dimensions,
                                      transmission_medium == transmission::shm ? "s" : "f",
                                      transmit,
                                      target_cols,
                                      target_rows,
                                      24,
                                      IMAGE_Z);
}

std::string get_highlight_sqeuence(const std::string& filepath, int img_id,
                                   const geometry::PixelSize& img_dimensions,
                                   const geometry::PixelSize& offsets,
                                   const geometry::PixelSize& crop_dimensions,
                                   transmission transmission_medium, bool transmit, int target_cols,
                                   int target_rows) {
  return detail::build_kitty_sequence(filepath,
                                      img_id,
                                      img_dimensions,
                                      offsets,
                                      crop_dimensions,
                                      transmission_medium == transmission::shm ? "s" : "f",
                                      transmit,
                                      target_cols,
                                      target_rows,
                                      32,
                                      HIGHLIGHT_Z);
}

std::string get_dim_layer(int term_width, int term_height) {
  const std::string b64_block = detail::b64_black_pixel_3x3(100);
  // create a 3 x 3 block
  // crop out the middle pixel
  // use that pixel and stretch to prevent interpolation from affecting
  // transparency
  std::string result = std::format(
      "\x1b_Ga=T,q=2,f=32,C=1,z={},s={},v={},c={},r={},x={},y={},w="
      "{},h={};{}\x1b\\",
      DIM_LAYER_Z,  // below written layer
      3,
      3,
      term_width,
      term_height,
      1,
      1,
      1,
      1,
      b64_block);
  return result;
}

std::string clear_dim_layer() { return std::format("\x1b_Ga=d,d=Z,z={}\x1b\\", DIM_LAYER_Z); }

}  // namespace kitty
