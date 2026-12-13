#pragma once

#include <vector>

#include "utils/geometry.h"
#include "utils/tempfile.h"

namespace pdf {
/**
 * @brief Create a highlight layer to be placed above the rendered image.
 * @param displayed_specs Highlight layer pixel dimensions. Should match actual image dimensions to
 * act as an overlay.
 * @param quads Transformed bounding box coordinates.
 * @return A Tempfile buffer than can be used to transmit a layer to the terminal using the kitty
 * graphics protocol.
 */
Tempfile render_highlight_layer(const geometry::PixelSize& displayed_specs,
                                const std::vector<geometry::RasterQuad>& quads);
}  // namespace pdf