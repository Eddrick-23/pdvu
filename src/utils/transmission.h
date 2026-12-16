#pragma once

namespace pdvu {

/**
 * @brief Storage medium used to transmit rendered images to the terminal.
 */
enum class Transmission {
  tempfile,
  shm,
};

}  // namespace pdvu
