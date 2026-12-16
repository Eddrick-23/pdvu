#pragma once
#include <format>
#include <string>

#include "utils/geometry.h"
#include "utils/transmission.h"

namespace kitty::detail {
// encode 3 bytes of data per chunk into 4 bytes
// divide 24 bits into 4 groups of 6
// Add two 00s in front of each group of 6 to expand to 32 bits
// Each byte is then mapped to a number less than 64 based on the lookup table
constexpr std::string base64_encode(const std::string& input) {
  constexpr char lookup[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((input.length() + 2) / 3) * 4);

  int val = 0;
  int valb = -6;
  for (const char c : input) {
    val = (val << 8) + static_cast<unsigned char>(c);
    valb += 8;
    while (valb >= 0) {
      out.push_back(lookup[(val >> valb) & 0x3F]);
      valb -= 6;
    }
  }
  if (valb > -6) out.push_back(lookup[((val << 8) >> (valb + 8)) & 0x3F]);
  while (out.size() % 4) out.push_back('=');
  return out;
}

inline std::string b64_black_pixel_3x3(int opacity) {
  // 3x3 due to interpolation on some terminals
  std::string pixel;
  pixel.push_back(0);
  pixel.push_back(0);
  pixel.push_back(0);
  const int alpha_channel = opacity * 255 / 100;  // map from 0 to 100%
  pixel.push_back(static_cast<char>(alpha_channel));
  std::string image_data;
  for (int i = 0; i < 9; ++i) {
    image_data += pixel;
  }
  return base64_encode(image_data);
}

inline std::string build_kitty_sequence(const std::string& filepath, int img_id,
                                        const geometry::PixelSize& img_dimensions,
                                        const geometry::PixelSize& offsets,
                                        const geometry::PixelSize& crop_dimensions,
                                        pdvu::Transmission transmission_medium, bool transmit,
                                        int target_cols, int target_rows, int pixel_format,
                                        int z_index) {
  std::string sequence;
  if (transmit) {
    // save the full image first
    sequence += std::format(
        "\x1b_Ga=t,q=2,i={},t={},f={},s={},v={};{}"
        "\x1b\\",
        img_id,
        transmission_medium == pdvu::Transmission::shm ? "s" : "f",
        pixel_format,
        img_dimensions.width,
        img_dimensions.height,
        base64_encode(filepath));
  }
  sequence += std::format(  // read and display
      "\x1b_Ga=p,q=2,i={},p={},C=1,z={},x={},y={},w={},h={}{}{}\x1b\\",
      img_id,
      img_id,
      z_index,
      offsets.width,           // offset right from top left
      offsets.height,          // offset down from top left
      crop_dimensions.width,   // width of visible area -> rectangle width
      crop_dimensions.height,  // height of visible area -> rectangle height
      target_cols != 0 ? std::format(",c={}", target_cols) : "",
      target_rows != 0 ? std::format(",r={}", target_rows) : "");
  return sequence;
}
}  // namespace kitty::detail
