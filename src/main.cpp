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
  dropped += count;
  count = head = 0;
  retryAt = millis() + 30000;
}
void processLine(char *s) {
  int seq = -1;
  if (s[0] == '#') {
    if (strlen(s) < 4 || hexDigit(s[1]) < 0 || hexDigit(s[2]) < 0 || s[3] != ' ') {
      disconnectNode();
      return;
    }
    seq = (hexDigit(s[1]) * 16 + hexDigit(s[2]) + 1) & 255;
    s += 4;
  }
  if (*s == '7') {
    Serial.println("Login rejected");
    disconnectNode();
    retryAt = millis() + 300000;
    return;
  }
  if (!strncmp(s, "2:", 2) && strlen(s) == 6)
    linkTcp.printf("%s:0000\n", s);
  if (!strncmp(s, "4:", 2)) {
    slots = slotMask(s + 2);
    if (!slots) {
      disconnectNode();
      return;
    }
  }
  if (*s == '6' || *s == '5') {
    Page p{};
    if (slots && parsePage(s, p)) {
      received++;
      if (ENABLE_TX && validTime() && radioOK && count < 48) {
        p.arrival = millis();
        queueBuf[(head + count++) % 48] = p;
      } else if (ENABLE_TX)
        dropped++;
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
    if (!linkTcp.connect(SERVER_NAME, 43434, 3000))
      return;
    online = true;
    lastRx = millis();
    linkTcp.printf("[OK5TVR-TTGO v0.1.0 %s %s]\n", TX_CALL, AUTH_KEY);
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
  if (!ENABLE_TX || !count || !online || !radioOK || !slots)
    return;
  Page &p = queueBuf[head];
  if (!validTime() || millis() - p.arrival > 120000)
    dropped++;
  else {
    frame.encode(p);
    timeval now;
    gettimeofday(&now, nullptr);
    if (!allowed(uint64_t(now.tv_sec) * 1000 + now.tv_usec / 1000, slots,
                 frame.n))
      return;
    if (rf::send(frame))
      transmitted++;
    else {
      errors++;
      radioOK = false;
    }
  }
  head = (head + 1) % 48;
  count--;
}
void setup() {
  Serial.begin(115200);
  Wire.begin(21, 22);
  oled = screen.begin(SSD1306_SWITCHCAPVCC, 0x3c, false, false);
  SPI.begin(5, 19, 27, 18);
  radioOK = rf::init();
  configured = *WIFI_NAME && *SERVER_NAME && *TX_CALL && *AUTH_KEY;
  if (!configured)
    return;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NAME, WIFI_PASS);
  sntp_set_time_sync_notification_cb(synced);
  sntp_set_sync_interval(900000);
  configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
}
void loop() {
  network();
  dispatch();
  if (millis() - lastDisplay >= 2000) {
    lastDisplay = millis();
    char status[180];
    snprintf(status, sizeof status,
             "TTGO DAPNET %s\n%s RF:%s\nNTP:%s mask:%04X\nQ:%u RX:%lu\nTX:%lu "
             "ERR:%lu\nDrop:%lu\n",
             ENABLE_TX ? "TX" : "MON",
             !configured ? "CONFIG"
             : slots     ? "ONLINE"
             : online    ? "LOGIN"
                         : "OFFLINE",
             radioOK ? "OK" : "ERR", validTime() ? "OK" : "WAIT", slots, count,
             (unsigned long)received, (unsigned long)transmitted,
             (unsigned long)errors, (unsigned long)dropped);
    Serial.print(status);
    if (oled) {
      screen.clearDisplay();
      screen.setTextColor(SSD1306_WHITE);
      screen.setCursor(0, 0);
      screen.print(status);
      screen.display();
    }
  }
  delay(2);
}
