#pragma once
#include <stdint.h>

constexpr uint32_t defaultChannelHz = 439987500u;
inline bool validChannel(uint32_t hz, int offset) {
  const int64_t tuned = int64_t(hz) + offset;
  return hz >= 430000000 && hz < 440000000 &&
         tuned >= 430000000 && tuned < 440000000;
}

// Read decimal MHz directly into integer Hz without rounding floats.
inline bool parseChannel(const char *p, int offset, uint32_t &out) {
  uint32_t hz = 0;
  for (int i = 0; i < 3; ++i) {
    if (*p < '0' || *p > '9') return false;
    hz = hz * 10 + (*p++ - '0');
  }
  hz *= 1000000;
  if (*p) {
    if (*p != ',' && *p != '.') return false;
    if (!*++p) return false;
    for (unsigned scale = 100000; *p; scale /= 10) {
      if (!scale || *p < '0' || *p > '9') return false;
      hz += scale * (*p++ - '0');
    }
  }
  if (!validChannel(hz, offset)) return false;
  out = hz;
  return true;
}

inline uint32_t frfWord(uint32_t hz, int offset) {
  return ((int64_t(hz) + offset) * 524288 + 16000000) / 32000000;
}
