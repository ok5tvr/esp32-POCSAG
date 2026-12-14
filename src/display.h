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
bool showPassword = false;
std::atomic<bool> sleeping(false);
SemaphoreHandle_t oledMutex;
struct OledGuard {
  OledGuard() { xSemaphoreTake(oledMutex, portMAX_DELAY); }
  ~OledGuard() { xSemaphoreGive(oledMutex); }
};
bool passwordVisible() {
  return showPassword && oledPhase(millis(), awakeAt) == OledPhase::Info;
}

// Draw the small ring directly: the built-in font does not decode UTF-8 º.
void drawFish(uint32_t elapsed) {
  const FishPose fish = fishPose(elapsed);
  const char *body = fish.right ? "><((( >" : "< )))><";
  screen.clearDisplay();
  for (int i = 0; i < 7; ++i) {
    int x = fish.x + 6 * i;
    if (body[i] == ' ')
      screen.drawCircle(x + 2, fish.y + 2, 1, SSD1306_WHITE);
    else
      screen.drawChar(x, fish.y, body[i], SSD1306_WHITE, SSD1306_BLACK, 1);
  }
  screen.display();
}

// Keep the animation moving while the main loop streams an RF frame.
void runSaver(void *) {
  bool swimming = false;
  for (;;) {
    {
      OledGuard guard;
      uint32_t now = millis();
      OledPhase phase = oledPhase(now, awakeAt);
      if (sleeping || phase == OledPhase::Info) {
        swimming = false;
      } else if (phase == OledPhase::Off) {
        screen.ssd1306_command(SSD1306_DISPLAYOFF);
        sleeping = true;
        swimming = false;
      } else {
        if (!swimming) {
          screen.ssd1306_command(SSD1306_SETCONTRAST);
          screen.ssd1306_command(0x20);
          swimming = true;
        }
        drawFish(now - awakeAt - infoMs);
      }
    }
    delay(swimming ? 60 : 100);
  }
}
String lastIP;
void wakeOLED(bool password = false) {
  OledGuard guard;
  awakeAt = millis();
  lastDraw = awakeAt - 1000;
  showPassword = password;
  sleeping = false;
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
      if (!passwordVisible()) wakeOLED();
    }
  }
  unsigned action = buttonAction.exchange(0);
  if (action == 3 && !restartPending) {
    enterSetup();
    return;
  }
  if (action)
    wakeOLED(action == 2);
  if (wakeRequested.exchange(false) && (!passwordVisible()))
    wakeOLED();
  if (!oled || sleeping)
    return;
  uint32_t now = millis();
  if (oledPhase(now, awakeAt) != OledPhase::Info || now - lastDraw < 1000)
    return;
  OledGuard displayGuard;
  lastDraw = now;
  screen.clearDisplay();
  screen.setTextWrap(false);
  screen.setTextColor(SSD1306_WHITE);
  int x = 1 + (now / 5000) % 6, y = 1 + (now / 7000) % 5;
  auto row = [&](int i, String value) {
    screen.setCursor(x, y + 10 * i);
    screen.print(value.substring(0, 20));
  };
  if (apVisible() || showPassword) {
    row(0, apVisible() ? apName : "DAPNET / admin");
    row(1, ip);
    row(2, apVisible() ? "WiFi + admin key" : "Admin password");
    row(3, cfg.admin);
    row(5, "User: admin");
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
