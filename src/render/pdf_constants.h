#pragma once

namespace pdf {
constexpr int g_pad = 3;  ///< 3 bytes per pixel for RGB format data
constexpr float g_base_zoom = 1.0;

enum class Transmission { tempfile, shm };
}  // namespace pdf