#pragma once
#include "indicator.h"
#include "oled_timer.h"
#ifndef DAPNET_LED_ACTIVE_LOW
#define DAPNET_LED_ACTIVE_LOW 0
#endif
uint32_t awakeAt, lastDraw;
std::atomic<unsigned> buttonAction(0);
// Sample independently of blocking DAPNET connections and FIFO writes.
void readButton(void *) {
  uint32_t start = 0;
  bool held = false;
  for (;;) {
    bool down = digitalRead(0) == LOW;
    uint32_t now = millis();
    if (down && !held)
      start = now;
    if (held && !down && now - start >= 40)
      buttonAction = now - start >= 6000 ? 3 : now - start >= 2000 ? 2 : 1;
    held = down;
    Snapshot state;
    {
      Guard guard;
      state = snap;
    }
    bool lit = ledLevel(now, sending.load(), state.radio, apVisible(),
                        state.mask && state.ntp && state.tcp);
    digitalWrite(LED_BUILTIN, lit != bool(DAPNET_LED_ACTIVE_LOW));
    delay(20);
  }
}
bool sleeping = false, dimmed = false, showPassword = false;
String lastIP;
void wakeOLED(bool password = false) {
  awakeAt = millis();
  lastDraw = awakeAt - 1000;
  showPassword = password;
  sleeping = dimmed = false;
  if (oled) {
    screen.ssd1306_command(SSD1306_DISPLAYON);
    screen.ssd1306_command(SSD1306_SETCONTRAST);
    screen.ssd1306_command(0x58);
  }
}
void enterSetup();
void displayTick() {
  String ip = apVisible()                         ? WiFi.softAPIP().toString()
              : WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                              : "";
  if (ip != lastIP) {
    lastIP = ip;
    Serial.printf("IP %s\n", ip.c_str());
    note(ip.length() ? "IP acquired" : "WiFi disconnected");
    static bool seen = false;
    if (ip.length() && !seen) {
      seen = true;
      if (!showPassword || sleeping) wakeOLED();
    }
  }
  unsigned action = buttonAction.exchange(0);
  if (action == 3 && !restartPending) {
    enterSetup();
    return;
  }
  if (action)
    wakeOLED(action == 2);
  if (wakeRequested.exchange(false) && (!showPassword || sleeping))
    wakeOLED();
  if (!oled || sleeping)
    return;
  // Sample only after every wakeOLED call. A previous tick can underflow age.
  uint32_t now = millis();
  uint32_t age = now - awakeAt;
  if (oledOff(now, awakeAt)) {
    screen.ssd1306_command(SSD1306_DISPLAYOFF);
    sleeping = true;
    return;
  }
  if (age >= 15000 && !dimmed) {
    screen.dim(true);
    dimmed = true;
  }
  if (now - lastDraw < 1000)
    return;
  lastDraw = now;
  screen.clearDisplay();
  screen.setTextWrap(false);
  screen.setTextColor(SSD1306_WHITE);
  int x = 1 + (now / 5000) % 6, y = 1 + (now / 7000) % 5;
  auto row = [&](int i, String value) {
    screen.setCursor(x, y + 10 * i);
    screen.print(value.substring(0, 20));
  };
  if (age < 60000 && (apVisible() || showPassword)) {
    row(0, apVisible() ? apName : "DAPNET / admin");
    row(1, ip);
    row(2, apVisible() ? "WiFi + admin key" : "Admin password");
    row(3, cfg.admin);
    row(5, "User: admin");
  } else if (apVisible()) {
    row(0, apName);
    row(1, ip);
    row(3, "BOOT / USB SHOW");
  } else if (!ip.length()) {
    unsigned code = wifiReason.load();
    row(0, fromNvs ? "WiFi / NVS" : "WiFi / config");
    row(1, cfg.ssid);
    row(2, associated ? "Waiting DHCP" : wifiHint(code));
    row(3, code ? String("Reason ") + code : String(""));
    row(4, "Auto retry");
    row(5, "BOOT 6s: setup AP");
  } else {
    row(0, String(cfg.call) + " " + (cfg.tx ? "TX" : "MON"));
    row(1, ip.length() ? "IP " + ip : "WiFi ...");
    row(2, String(slots    ? "ONLINE"
                  : online ? "LOGIN"
                           : "OFFLINE") +
               (validTime() ? " NTP OK" : " NTP WAIT"));
    row(3, String(radioOK ? "RF OK" : "RF ERR") + "  Q " + count);
    row(4, String("RX ") + received + " TX " + transmitted);
    row(5, !digitalRead(0) ? "2s key / 6s AP" : "dapnet.local");
  }
  screen.display();
}
