#pragma once
#include <stdint.h>

// Sampled every 20 ms by the button task, independent of network and OLED.
inline bool ledLevel(uint32_t ms, bool tx, bool radio, bool ap, bool ready) {
  if (tx)
    return true;
  if (!radio)
    return ms % 250 < 125;
  const uint32_t phase = ms % 2000;
  if (ap)
    return phase < 100 || (phase >= 240 && phase < 340);
  if (!ready)
    return ms % 1000 < 300;
  return phase < 80;
}
