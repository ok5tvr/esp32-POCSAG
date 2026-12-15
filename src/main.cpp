#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>
#if __has_include("dapnet_config.h")
#include "dapnet_config.h"
#else
#include "config.example.h"
#endif
#include "radio.h"
#include "state.h"
#include "services.h"
#include "web.h"
static_assert(POWER_DBM >= 2 && POWER_DBM <= 17, "Use 2..17 dBm");
static_assert(OFFSET_HZ >= -3000 && OFFSET_HZ <= 3000, "Check calibration");
WiFiClient linkTcp;
Adafruit_SSD1306 screen(128, 64, &Wire, -1);
bool oled, radioOK, online, configured;
volatile uint32_t syncAt;
uint32_t retryAt, lastRx, lastDisplay, received, transmitted, dropped, errors;
uint16_t slots;
Page queueBuf[48];
unsigned head, count;
char line[400];
unsigned used;
Frame frame;
void synced(timeval *) { syncAt = millis(); }
bool validTime() {
  uint32_t t = syncAt;
  return t && millis() - t < 3600000UL;
}
void disconnectNode() {
  linkTcp.stop();
  online = false;
  slots = 0;
  used = 0;
  note("DAPNET disconnected");
  for (unsigned i = 0; i < count; i++)
    markPage(queueBuf[(head + i) % 48], "DROP");
  if(traffic){ Guard g; traffic->current(uptimeSec()).failed+=count; }
  dropped += count;
  count = head = 0;
  retryAt = millis() + 30000;
}
void enqueue(Page &p) {
  if(!p.kind) p.kind=classify(p.ric,p.msg,cfg.ric);
  if(traffic){Guard g;traffic->incoming(uptimeSec(),p.ric,p.kind>=LOCAL_MSG);}
  if (cfg.tx) {
    const char *reason = filtersReady ? filters.check(rxPattern, p.ric, p.msg) : "FILTER ERR";
    if (reason) {
      if(traffic){Guard g;traffic->current(uptimeSec()).filtered++;}
      ++filteredCount;
      recordPage(p, reason, validTime());
      return;
    }
  }
  if (cfg.tx && validTime() && radioOK && count < 48 && txSlots(slots, cfg.slotSelection)) {
    recordPage(p, "QUEUE", true);
    p.arrival = millis();
    queueBuf[(head + count++) % 48] = p;
  } else {
    recordPage(p, !cfg.tx ? "MON" : slots && !txSlots(slots, cfg.slotSelection) ? "NO SLOT" : "DROP", validTime());
    if (cfg.tx) {
      if(traffic){Guard g;traffic->current(uptimeSec()).failed++;}
      dropped++;
    }
  }
}
void processLine(char *s) {
  int seq = -1;
  if (s[0] == '#') {
    if (strlen(s) < 4 || hexDigit(s[1]) < 0 || hexDigit(s[2]) < 0 ||
        s[3] != ' ') {
      disconnectNode();
      return;
    }
    seq = (hexDigit(s[1]) * 16 + hexDigit(s[2]) + 1) & 255;
    s += 4;
  }
  if (*s == '7') {
    note("Login rejected");
    Serial.println("Login rejected");
    disconnectNode();
    retryAt = millis() + 300000;
    return;
  }
  if (!strncmp(s, "2:", 2) && strlen(s) == 6)
    linkTcp.printf("%s:0000\n", s);
  if (!strncmp(s, "4:", 2)) {
    slots = slotMask(s + 2);
    if (slots)
      note(txSlots(slots, cfg.slotSelection) ? "Slots assigned" : "No matching TX slots");
    if (!slots) {
      disconnectNode();
      return;
    }
  }
  if (*s == '6' || *s == '5') {
    Page p{};
    if (slots && parsePage(s, p)) {
      received++;
      enqueue(p);
    } else
      dropped++;
  }
  if (seq >= 0)
    linkTcp.printf("#%02X +\n", seq);
  else if (*s != '+')
    linkTcp.print("+\n");
}
void network() {
  if (online && (!linkTcp.connected() || WiFi.status() != WL_CONNECTED ||
                 millis() - lastRx > 180000))
    disconnectNode();
  if (!online) {
    if (!configured || WiFi.status() != WL_CONNECTED ||
        int32_t(millis() - retryAt) < 0)
      return;
    retryAt = millis() + 30000;
    if (!linkTcp.connect(cfg.server, 43434, 3000))
      return;
    online = true;
    lastRx = millis();
    linkTcp.printf("[OK5TVR-TTGO v0.4.0 %s %s]\n", cfg.call, cfg.key);
  }
  for (int i = 0; i < 1024 && online && linkTcp.available(); i++) {
    int c = linkTcp.read();
    if (c < 0)
      break;
    lastRx = millis();
    if (c == '\r')
      continue;
    if (c == '\n') {
      line[used] = 0;
      if (used)
        processLine(line);
      used = 0;
    } else if (!c || used >= sizeof(line) - 1) {
      disconnectNode();
      return;
    } else
      line[used++] = c;
  }
}
void dispatch() {
  if (!cfg.tx || !count || !online || !radioOK || !slots)
    return;
  Page &p = queueBuf[head];
  if (!validTime() || millis() - p.arrival > 120000) {
    if(traffic){Guard g;traffic->current(uptimeSec()).failed++;}
    markPage(p, "DROP");
    dropped++;
  } else {
    frame.encode(p);
    timeval now;
    gettimeofday(&now, nullptr);
    if (!allowed(uint64_t(now.tv_sec) * 1000 + now.tv_usec / 1000,
                 txSlots(slots, cfg.slotSelection), frame.n))
      return;
    sending = true;
    if (restartPending) {
      sending = false;
      return;
    }
    markPage(p, "TX...");
    bool ok = rf::send(frame);
    sending = false;
    markPage(p, ok ? "TX" : "ERR");
    note(ok ? "TX complete" : "Radio error");
    if (ok) {
      if(traffic){
        Guard g;
        unsigned slot=((uint64_t(now.tv_sec)*1000+now.tv_usec/1000)/6400)%16;
        traffic->sent(uptimeSec(),p.ric,slot,frame.n);
      }
      transmitted++;
    }
    else {
      if(traffic){Guard g;traffic->current(uptimeSec()).failed++;}
      errors++;
      radioOK = false;
    }
  }
  head = (head + 1) % 48;
  count--;
}
#include "display.h"
WifiPlan wifiPlan;
bool apReady = false;
uint32_t apRetryAt;
bool startAP(bool rescue) {
  apRetryAt = millis();
  apReady = WiFi.mode(rescue ? WIFI_AP_STA : WIFI_AP) &&
            WiFi.softAP(apName.c_str(), cfg.admin);
  rescueAP = rescue && apReady;
  if (apReady) {
    Serial.printf("Setup AP %s: %s\n", apName.c_str(),
                  WiFi.softAPIP().toString().c_str());
    note("Setup AP");
    wakeOLED();
  } else {
    Serial.println("Setup AP failed");
  }
  return apReady;
}
// Run on the loop task, outside a blocking RF send. No RTC flag or reset needed.
void enterSetup() {
  if (restartPending || updating) return;
  configured = false;
  if (online) disconnectNode();
  setupAP = true;
  if (WiFi.getMode() & WIFI_STA) WiFi.disconnect(false, false);
  startAP(false);
}
void usbCommands() {
  static char cmd[32];
  static unsigned used = 0;
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    int c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (used < sizeof cmd && used && !restartPending && !updating) {
        cmd[used] = 0;
        if (!strcmp(cmd, "SHOW")) {
          wakeOLED(true);
          // Local USB request only. Never log the DAPNET or home Wi-Fi key.
          Serial.printf("Web user: admin\r\nAdmin / setup AP password: %s\r\n",
                        cfg.admin);
          if (apVisible())
            Serial.printf("Setup AP: %s  http://%s/\r\n", apName.c_str(),
                          WiFi.softAPIP().toString().c_str());
          if (WiFi.status() == WL_CONNECTED)
            Serial.printf("LAN: http://%s/\r\n", WiFi.localIP().toString().c_str());
        }
        if (!strcmp(cmd, "AP")) enterSetup();
        if (!strcmp(cmd, "RESTART")) ESP.restart();
        if (!strcmp(cmd, "WIFI RESET")) {
          Config clean = cfg;
          memset(clean.ssid, 0, sizeof clean.ssid);
          memset(clean.pass, 0, sizeof clean.pass);
          if (prefs.putBytes("v2", &clean, sizeof clean) == sizeof clean) {
            Serial.println("WiFi cleared. Restarting into setup.");
            Serial.flush();
            ESP.restart();
          } else Serial.println("WiFi reset failed: NVS write");
        }
      }
      used = 0;
    } else if (used < sizeof cmd) cmd[used++] = char(c);
  }
}
void wifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
    associated = true;
    wifiReason = 0;
    Serial.println("WiFi associated, waiting for DHCP");
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    associated = false;
    unsigned reason = info.wifi_sta_disconnected.reason;
    // Do not replace the useful reason with our local disconnect.
    if (reason != 8) {
      wifiReason = reason;
      Serial.printf("WiFi: %s (%u)\n", wifiHint(reason), reason);
    }
  }
}
void startWifi() {
  wifiPlan.attemptAt = millis();
  Serial.printf("WiFi: connecting via %s, SSID: %s\n",
                fromNvs ? "NVS" : "config", cfg.ssid);
  WiFi.begin(cfg.ssid, cfg.pass);
}
void wifiTick() {
  if (updating) return;
  if (setupAP) {
    if (!apReady && millis() - apRetryAt >= 10000) startAP(false);
    return;
  }
  bool connected = WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) != 0;
  if (connected) wifiReason = 0;
  switch (wifiPlan.step(millis(), connected, associated.load(), rescueAP.load(),
                        rescueAP && WiFi.softAPgetStationNum() > 0)) {
  case WifiStep::StartAP:
    startAP(true);
    break;
  case WifiStep::StopAP:
    if (WiFi.softAPdisconnect(true)) {
      rescueAP = false;
      apReady = false;
      if (!passwordVisible()) wakeOLED();
    }
    break;
  case WifiStep::Disconnect:
    if (associated) Serial.println("DHCP timeout");
    WiFi.disconnect(false, false);
    associated = false;
    break;
  case WifiStep::Begin:
    startWifi();
    break;
  default: break;
  }
}
void setup() {
  Serial.begin(115200);
  Serial.println("DAPNET v0.4.0 | USB: SHOW / AP / RESTART / WIFI RESET");
  pinMode(0, INPUT_PULLUP);
  lockState = xSemaphoreCreateMutex();
  oledMutex = xSemaphoreCreateMutex();
  configASSERT(oledMutex);
  testQueue = xQueueCreate(4, sizeof(Page));
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  loadConfig();
  Wire.begin(21, 22);
  for (uint8_t addr = 0x3c; addr <= 0x3d && !oled; ++addr) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      oled = screen.begin(SSD1306_SWITCHCAPVCC, addr, false, false);
      if (oled) Serial.printf("OLED I2C 0x%02X\n", addr);
    }
  }
  if (!oled) Serial.println("OLED missing on I2C (SDA 21, SCL 22)");
  SPI.begin(5, 19, 27, 18);
  radioOK = rf::init();
  configured = !setupAP && *cfg.server && *cfg.call && *cfg.key;
  if (setupAP) {
    startAP(false);
  } else {
    WiFi.mode(WIFI_STA);
    wifiPlan.offlineAt = millis();
    WiFi.onEvent(wifiEvent);
    WiFi.setAutoReconnect(false);
    startWifi();
    sntp_set_time_sync_notification_cb(synced);
    sntp_set_sync_interval(900000);
    configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
  }
  pinMode(LED_BUILTIN, OUTPUT);
  snap.radio = radioOK;
  wakeOLED();
  displayTick();
  if (oled && xTaskCreatePinnedToCore(runSaver, "oled", 3072, nullptr, 1,
                                    nullptr, 0) != pdPASS) {
    Serial.println("OLED saver unavailable");
    screen.ssd1306_command(SSD1306_DISPLAYOFF);
    oled = false;
  }
  xTaskCreatePinnedToCore(readButton, "button", 2048, nullptr, 1, nullptr, 0);
  loadServices();
  if(opt.aprs && xTaskCreatePinnedToCore(aprsWorker,"aprs",5120,nullptr,1,nullptr,0)!=pdPASS)
    aprsStatus=-1;
  xTaskCreatePinnedToCore(serve, "http", 12288, nullptr, 1, nullptr, 0);
}
void loop() {
  static bool mdns = false, hadTime = false;
  if (restartPending) {
    delay(10);
    return;
  }
  usbCommands();
  wifiTick();
  if (!setupAP && WiFi.status() == WL_CONNECTED && !mdns) {
    mdns = MDNS.begin("dapnet");
    if (mdns)
      MDNS.addService("http", "tcp", 80);
  }
  if (hadTime != validTime()) {
    hadTime = validTime();
    note(hadTime ? "NTP OK" : "NTP expired");
  }
  network();
  Page test{};
  if (xQueueReceive(testQueue, &test, 0) == pdTRUE)
    enqueue(test);
  displayTick();
  {
    Guard guard;
    snap = {received, transmitted, dropped, errors,     count,
            slots,    radioOK,     online,  validTime()};
  }
  dispatch();
  if (millis() - lastDisplay >= 5000) {
    lastDisplay = millis();
    Serial.printf(
        "DAPNET %s %s RF:%d NTP:%d mask:%04X TXmask:%04X Q:%u RX:%u TX:%u ERR:%u Drop:%u\n",
        cfg.tx ? "TX" : "MON",
        slots    ? "ONLINE"
        : online ? "LOGIN"
                 : "OFFLINE",
        radioOK, validTime(), slots, txSlots(slots, cfg.slotSelection), count, received, transmitted, errors,
        dropped);
  }
  delay(5);
}
