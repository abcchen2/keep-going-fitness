#pragma once

#ifdef __cplusplus
#include <esp32-hal-spi.h>

// Arduino_GFX 1.6.4 uses the pre-3.3.12 one-argument SPI helper.
inline uint32_t spiFrequencyToClockDiv(uint32_t frequency) {
  return spiFrequencyToClockDiv(nullptr, frequency);
}
#endif
