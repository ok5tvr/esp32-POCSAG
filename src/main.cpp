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
  dropped += count;
  count = head = 0;
  retryAt = millis() + 30000;
}
void enqueue(Page &p) {
  if (cfg.tx && validTime() && radioOK && count < 48 && slots) {
    recordPage(p, "QUEUE", true);
    p.arrival = millis();
    queueBuf[(head + count++) % 48] = p;
  } else {
    recordPage(p, cfg.tx ? "DROP" : "MON", validTime());
    if (cfg.tx)
      dropped++;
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
      note("Slots assigned");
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
    linkTcp.printf("[OK5TVR-TTGO v0.2.2 %s %s]\n", cfg.call, cfg.key);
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
    markPage(p, "DROP");
    dropped++;
  } else {
    frame.encode(p);
    timeval now;
    gettimeofday(&now, nullptr);
    if (!allowed(uint64_t(now.tv_sec) * 1000 + now.tv_usec / 1000, slots,
                 frame.n))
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
    if (ok)
      transmitted++;
    else {
      errors++;
      radioOK = false;
    }
  }
  head = (head + 1) % 48;
  count--;
}
#include "display.h"
uint32_t wifiSince;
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
  wifiSince = millis();
  Serial.printf("WiFi: connecting via %s, SSID: %s\n",
                fromNvs ? "NVS" : "config", cfg.ssid);
  WiFi.begin(cfg.ssid, cfg.pass);
}
void wifiTick() {
  if (setupAP) return;
  if (WiFi.status() == WL_CONNECTED) {
    wifiSince = millis();
    wifiReason = 0;
  } else if (retryWifi(millis(), wifiSince, associated.load())) {
    if (associated) Serial.println("DHCP timeout");
    WiFi.disconnect(false, false);
    startWifi();
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(0, INPUT_PULLUP);
  lockState = xSemaphoreCreateMutex();
  testQueue = xQueueCreate(1, sizeof(Page));
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  loadConfig();
  Wire.begin(21, 22);
  oled = screen.begin(SSD1306_SWITCHCAPVCC, 0x3c, false, false);
  SPI.begin(5, 19, 27, 18);
  radioOK = rf::init();
  configured = !setupAP && *cfg.server && *cfg.call && *cfg.key;
  if (setupAP) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apName.c_str(), cfg.admin);
    note("Setup AP");
  } else {
    WiFi.mode(WIFI_STA);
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
  xTaskCreatePinnedToCore(readButton, "button", 2048, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(serve, "http", 12288, nullptr, 1, nullptr, 0);
}
void loop() {
  static bool mdns = false, hadTime = false;
  if (restartPending) {
    delay(10);
    return;
  }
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
        "DAPNET %s %s RF:%d NTP:%d mask:%04X Q:%u RX:%u TX:%u ERR:%u Drop:%u\n",
        cfg.tx ? "TX" : "MON",
        slots    ? "ONLINE"
        : online ? "LOGIN"
                 : "OFFLINE",
        radioOK, validTime(), slots, count, received, transmitted, errors,
        dropped);
  }
  delay(5);
}
