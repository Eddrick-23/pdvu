#pragma once

#include <variant>
#include <vector>

#include "utils/geometry.h"
#include "utils/shm.h"
#include "utils/tempfile.h"
#include "utils/transmission.h"

namespace pdf {

using HighlightLayer = std::variant<Tempfile, SharedMemory>;

/**
 * @brief Renders highlights into an owning RGBA image buffer.
 *
 * Paints translucent yellow, axis-aligned bounding rectangles for the quads onto
 * a transparent image, clipping each rectangle to the image bounds. Empty input
 * produces a fully transparent layer.
 *
 * @param displayed_specs Layer pixel dimensions, matching the rendered page bitmap.
 * @param quads Highlight quads transformed into the bitmap's raster coordinates.
 * @param transmission Selects tempfile or POSIX shared-memory storage.
 * @return A HighlightLayer owning the selected Tempfile or SharedMemory buffer,
 * suitable for transmission with the Kitty graphics protocol.
 * @throws std::runtime_error If buffer allocation or memory mapping fails.
 * @note Keep the returned buffer alive until the terminal has read the image data.
 */
HighlightLayer render_highlight_layer(const geometry::PixelSize& displayed_specs,
                                      const std::vector<geometry::RasterQuad>& quads,
                                      pdvu::Transmission transmission);

}  // namespace pdf
