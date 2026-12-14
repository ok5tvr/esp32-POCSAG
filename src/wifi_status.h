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

enum class WifiStep { Wait, Disconnect, Begin, StartAP, StopAP };
struct WifiPlan {
  uint32_t offlineAt = 0, attemptAt = 0, apAttemptAt = 0;
  bool pending = false, triedAP = false;

  WifiStep step(uint32_t now, bool connected, bool linked, bool ap, bool client) {
    if (connected) {
      offlineAt = attemptAt = now;
      pending = triedAP = false;
      return ap && !client ? WifiStep::StopAP : WifiStep::Wait;
    }
    if (!ap && now - offlineAt >= 60000 &&
        (!triedAP || now - apAttemptAt >= 10000)) {
      triedAP = true;
      apAttemptAt = now;
      return WifiStep::StartAP;
    }
    // A scan can change the shared radio channel during setup.
    if (client) return WifiStep::Wait;
    if (pending) {
      if (now - attemptAt < 750) return WifiStep::Wait;
      pending = false;
      attemptAt = now;
      return WifiStep::Begin;
    }
    if (!retryWifi(now, attemptAt, linked)) return WifiStep::Wait;
    pending = true;
    attemptAt = now;
    return WifiStep::Disconnect;
  }
};
