#pragma once
#include <stdint.h>

// ESP-IDF disconnect reasons. Authentication failures can also be caused by
// incompatible security settings or a weak signal.
inline const char *wifiHint(unsigned reason) {
  switch (reason) {
  case 201: return "SSID not found";
  case 2:
  case 15:
  case 23:
  case 202:
  case 204: return "Check key/WPA";
  case 200: return "Signal lost";
  case 203: return "Assoc failed";
  case 0: return "Connecting";
  default: return "Disconnected";
  }
}
inline bool retryWifi(uint32_t now, uint32_t since, bool associated) {
  return uint32_t(now - since) >= (associated ? 45000u : 15000u);
}
