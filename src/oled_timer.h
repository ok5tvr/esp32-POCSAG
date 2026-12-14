#pragma once
#include <stdint.h>
inline bool oledOff(uint32_t now, uint32_t awakeAt) {
  return uint32_t(now - awakeAt) >= 300000u;
}
