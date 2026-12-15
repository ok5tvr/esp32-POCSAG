#pragma once
#include "pager.h"
#include "frequency.h"
#include <stddef.h>
#include "filters.h"
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <atomic>

struct Config {
  char ssid[33] = WIFI_NAME, pass[65] = WIFI_PASS, server[81] = SERVER_NAME,
       call[17] = TX_CALL, key[81] = AUTH_KEY, admin[49] = {};
  int power = POWER_DBM, offset = OFFSET_HZ;
  bool invert = INVERT_BITS, tx = ENABLE_TX;
  unsigned ric = 0;
  uint32_t channelHz = defaultChannelHz;
  uint32_t slotSelection = 0;
} cfg;
Preferences prefs;
TxFilters filters{};
Pattern rxPattern, webPattern;
bool filtersReady = true;
std::atomic<unsigned> filteredCount(0);
std::atomic<bool> setupAP(false), rescueAP(false), updating(false);
bool apVisible() { return setupAP || rescueAP; }
String apName, token;

#include "wifi_status.h"
std::atomic<unsigned> wifiReason(0);
std::atomic<bool> associated(false);
bool fromNvs = false;
String randomKey() {
  char key[17];
  snprintf(key, sizeof key, "%08X%08X", esp_random(), esp_random());
  return String(key);
}
void loadConfig() {
  prefs.begin("dapnet", false);
  if (prefs.isKey("txfilters")) {
    filtersReady = prefs.getBytesLength("txfilters") == sizeof filters &&
        prefs.getBytes("txfilters", &filters, sizeof filters) == sizeof filters &&
        !filters.rics[512] && !filters.block[512] && !filters.allow[512] &&
        !filters.check(rxPattern, 0, nullptr);
    if (!filtersReady) {
      filters = TxFilters{};
      Serial.println("Invalid TX filter storage, TX blocked");
    }
  }
  if (prefs.isKey("v2")) {
    // Before 0.3.1 the blob ended after ric, in 0.3.1 after channelHz.
    const size_t size = prefs.getBytesLength("v2");
    if (size == offsetof(Config, channelHz) ||
        size == offsetof(Config, slotSelection) || size == sizeof cfg)
      fromNvs = prefs.getBytes("v2", &cfg, size) == size;
  }
  if (!cfg.admin[0]) {
    String password = prefs.getString("admin", "");
    if (password.isEmpty()) {
      password = randomKey();
      prefs.putString("admin", password);
    }
    password.toCharArray(cfg.admin, sizeof cfg.admin);
  }
  token = randomKey();
  setupAP = !cfg.ssid[0];
  apName = "DAPNET-" + String(uint32_t(ESP.getEfuseMac() >> 24), HEX);
}
struct Snapshot {
  unsigned rx, tx, drop, err, q, mask;
  bool radio, tcp, ntp;
};
struct Entry {
  unsigned id, ric, fn, len;
  uint32_t when;
  const char *status;
  uint8_t kind;
  char msg[241];
};
struct Event {
  unsigned at;
  const char *what;
};
Snapshot snap{};
Entry historyBuf[100]{};
Event events[24]{};
unsigned lastId, eventId;
SemaphoreHandle_t lockState;
struct Guard {
  Guard() { xSemaphoreTake(lockState, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lockState); }
};
void note(const char *what) {
  Guard guard;
  events[eventId++ % 24] = {millis() / 1000, what};
}
void recordPage(Page &p, const char *status, bool timed) {
  Guard guard;
  p.id = ++lastId;
  auto &e = historyBuf[p.id % 100];
  e = {p.id,
       p.ric,
       p.fn,
       unsigned(strlen(p.msg)),
       timed ? uint32_t(time(nullptr)) : 0,
       status, p.kind,
       {}};
  strcpy(e.msg, p.msg);
}
void markPage(const Page &p, const char *status) {
  Guard guard;
  auto &e = historyBuf[p.id % 100];
  if (e.id == p.id)
    e.status = status;
}
std::atomic<bool> sending(false), wakeRequested(false), restartPending(false);
QueueHandle_t testQueue;
