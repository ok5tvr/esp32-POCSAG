#pragma once
#include "ui.h"
WebServer web(80);
bool otaOK, uploading;
bool auth() { return web.authenticate("admin", cfg.admin); }
bool authorized() { return auth() && web.header("X-Dapnet") == token; }
String quoteJson(const char *s) {
  String out = "\"";
  while (*s) {
    unsigned char c = *s++;
    if (c == '\n') { out += "\\n"; continue; }
    if (c == '\r') { out += "\\r"; continue; }
    if (c == '"' || c == '\\')
      out += '\\';
    out += char(c < 32 ? ' ' : c);
  }
  return out + "\"";
}
void reply(int code, String msg) {
  web.sendHeader("Cache-Control", "no-store");
  web.send(code, "application/json", msg);
}
void statusApi() {
  Snapshot s;
  Event logCopy[24];
  unsigned ev;
  {
    Guard g;
    s = snap;
    ev = eventId;
    memcpy(logCopy, events, sizeof events);
  }
  timeval t;
  gettimeofday(&t, nullptr);
  char data[640];
  snprintf(
      data, sizeof data,
      R"({"rx":%u,"tx":%u,"drop":%u,"err":%u,"q":%u,"mask":%u,"radio":%d,"tcp":%d,"ntp":%d,"active":%d,"up":%u,"heap":%u,"rssi":%d,"utc":%lu,"slot":%u,"ip":"%s","log":[)",
      s.rx, s.tx, s.drop, s.err, s.q, s.mask, s.radio, s.tcp, s.ntp,
      int(sending.load()), unsigned(esp_timer_get_time() / 1000000),
      ESP.getFreeHeap(), int(WiFi.RSSI()), (unsigned long)t.tv_sec,
      unsigned(((uint64_t)t.tv_sec * 1000 + t.tv_usec / 1000) / 6400 % 16),
      (apVisible() ? WiFi.softAPIP() : WiFi.localIP()).toString().c_str());
  String out = data;
  for (unsigned i = 0; i < 24 && i < ev; i++) {
    auto e = logCopy[(ev - 1 - i) % 24];
    if (i)
      out += ',';
    out += "[" + String(e.at) + "," + quoteJson(e.what) + "]";
  }
  reply(200, out + "],\"filtered\":" + filteredCount.load() +
             ",\"txMask\":" + txSlots(s.mask, cfg.slotSelection) + "}");
}
void historyApi() {
  unsigned start = constrain(web.arg("start").toInt(), 0L, 90L);
  String out = "[";
  unsigned newest;
  {
    Guard g;
    newest = lastId;
  }
  for (unsigned i = start; i < start + 10 && i < newest; i++) {
    Entry e;
    {
      Guard g;
      e = historyBuf[(newest - i) % 100];
    }
    if (e.id != newest - i)
      continue;
    if (out.length() > 1)
      out += ',';
    out += "[" + String(e.when) + "," + e.ric + "," + e.fn + "," + e.len + "," +
           quoteJson(e.status) + "," + e.kind;
    if (web.arg("text") == "1")
      out += "," + quoteJson(e.msg);
    out += "]";
  }
  reply(200, out + "]");
}
bool field(const char *name, char *dst, size_t size, bool secret = false) {
  String v = web.arg(name);
  if (secret && !v.length())
    return true;
  if (!v.length() || v.length() >= size)
    return false;
  for (char c : v)
    if ((unsigned char)c < 32 ||
        (c == ' ' && strcmp(name, "ssid") && strcmp(name, "pass")))
      return false;
  v.toCharArray(dst, size);
  return true;
}
bool numberArg(const char *name, int lo, int hi, int &dst) {
  String v = web.arg(name);
  if (!v.length() || v.length() > 8)
    return false;
  char *end;
  long n = strtol(v.c_str(), &end, 10);
  if (*end || n < lo || n > hi)
    return false;
  dst = n;
  return true;
}
bool pauseForRestart() {
  restartPending = true;
  if (sending.load()) {
    restartPending = false;
    reply(409, "false");
    return false;
  }
  return true;
}
void restartSoon() {
  if (!pauseForRestart())
    return;
  reply(200, "true");
  delay(650);
  ESP.restart();
}
void saveFilters() {
  TxFilters next{};
  auto copyField = [](const char *key, char *dest) {
    if (!web.hasArg(key)) return false;
    String value = web.arg(key);
    value.replace("\r\n", "\n");
    if (value.length() > 512 || strlen(value.c_str()) != value.length()) return false;
    value.toCharArray(dest, 513);
    return true;
  };
  if (!copyField("rics",next.rics) || !copyField("block",next.block) ||
      !copyField("allow",next.allow)) {
    reply(400,quoteJson("512 B"));
    return;
  }
  const char *err = next.check(webPattern,0,nullptr);
  if (err) { reply(400,quoteJson(err)); return; }
  if (!pauseForRestart()) return;
  if (prefs.putBytes("txfilters",&next,sizeof next) != sizeof next) {
    restartPending=false;
    reply(500,"false");
    return;
  }
  restartSoon();
}
void saveConfig(bool wifiOnly) {
  Config c = cfg;
  int ric;
  if (!field("ssid", c.ssid, sizeof c.ssid) ||
      !field("pass", c.pass, sizeof c.pass, true)) {
    reply(400, "false");
    return;
  }
  if (web.arg("openWifi") == "1") {
    c.pass[0] = 0;
  } else if (strcmp(c.ssid, cfg.ssid) && !web.arg("pass").length()) {
    reply(400, "false");
    return;
  }
  if (!wifiOnly && (
      !field("server", c.server, sizeof c.server) || strpbrk(c.server, "/:") ||
      !field("call", c.call, sizeof c.call) ||
      !field("key", c.key, sizeof c.key, true) || !c.key[0] ||
      !numberArg("power", 2, 17, c.power) ||
      !numberArg("offset", -3000, 3000, c.offset) ||
      !numberArg("ric", 0, 2097151, ric))) {
    reply(400, "false");
    return;
  }
  if (!wifiOnly) {
    if (!parseChannel(web.arg("frequency").c_str(), c.offset, c.channelHz)) {
      reply(400, quoteJson("430 <= MHz < 440"));
      return;
    }
    String selected = web.arg("slotSelection");
    c.slotSelection = selected == "AUTO" ? 0 : slotMask(selected.c_str());
    if (selected != "AUTO" && (!c.slotSelection || selected.length() > 16)) {
      reply(400, quoteJson("Invalid slots"));
      return;
    }
    c.ric = ric;
    c.tx = web.arg("tx") == "1";
    c.invert = web.arg("invert") == "1";
  }
  if (!pauseForRestart())
    return;
  if (prefs.putBytes("v2", &c, sizeof c) != sizeof c) {
    restartPending = false;
    reply(500, "false");
    return;
  }
  restartSoon();
}
void uploadFirmware() {
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    otaOK = false;
    if (uploading)
      Update.abort();
    updating = true;
    uploading = authorized() && !cfg.tx && u.name == "firmware" &&
                Update.begin(UPDATE_SIZE_UNKNOWN);
    updating = uploading;
  } else if (uploading) {
    if (u.status == UPLOAD_FILE_END) {
      otaOK = Update.end(true);
      uploading = false;
      updating = false;
    } else if (u.status == UPLOAD_FILE_ABORTED ||
               (u.status == UPLOAD_FILE_WRITE &&
                Update.write(u.buf, u.currentSize) != u.currentSize)) {
      Update.abort();
      uploading = false;
      updating = false;
      otaOK = false;
    }
  }
}
#include "service_api.h"
void serve(void *) {
  const char *headers[] = {"X-Dapnet","X-Pager-Key"};
  web.collectHeaders(headers, 2);
  web.on("/", HTTP_GET, [] {
    if (!auth()) {
      web.requestAuthentication();
      return;
    }
    web.sendHeader("X-Frame-Options", "DENY");
    web.send_P(200, "text/html; charset=utf-8", UI);
  });
  web.on(
      "/ota", HTTP_POST,
      [] {
        if (!authorized() || cfg.tx || !otaOK) {
          reply(400, "false");
          return;
        }
        restartSoon();
      },
      uploadFirmware);
  web.onNotFound([] {
    if (web.uri()=="/integration") {
      if(!opt.home || web.header("X-Pager-Key")!=opt.key) {reply(403,"false");return;}
      if(web.method()==HTTP_GET) return integrationStatus();
      if(web.method()==HTTP_POST) return submitLocal();
      reply(405,"false"); return;
    }
    if (!auth()) {
      web.requestAuthentication();
      return;
    }
    String path = web.uri();
    if (web.method() == HTTP_GET) {
      if (path == "/traffic") return trafficApi();
      if (path == "/services") return serviceOptions();
      if (path == "/status")
        return statusApi();
      if (path == "/history")
        return historyApi();
      if (path == "/filters") {
        reply(200, String("{\"rics\":") + quoteJson(filters.rics) +
          ",\"block\":" + quoteJson(filters.block) +
          ",\"allow\":" + quoteJson(filters.allow) +
          ",\"valid\":" + int(filtersReady) + "}");
        return;
      }
      if (path == "/config") {
        reply(200, String("{\"token\":") + quoteJson(token.c_str()) +
                       ",\"ssid\":" + quoteJson(cfg.ssid) +
                       ",\"call\":" + quoteJson(cfg.call) + ",\"server\":" +
                       quoteJson(cfg.server) + ",\"power\":" + cfg.power +
                       ",\"slotSelection\":" + cfg.slotSelection +
                       ",\"channelHz\":" + cfg.channelHz +
                       ",\"offset\":" + cfg.offset + ",\"tx\":" + int(cfg.tx) +
                       ",\"invert\":" + int(cfg.invert) +
                       ",\"ric\":" + cfg.ric + ",\"ap\":" + int(apVisible()) + "}");
        return;
      }
    } else if (web.method() == HTTP_POST && authorized()) {
      if (path == "/local") return submitLocal();
      if (path == "/wake") {
        wakeRequested = true;
        reply(200, "true");
        return;
      }
      if (sending.load()) {
        reply(409, "false");
        return;
      }
      if (path == "/services") return saveServices();
      if (path == "/filters") return saveFilters();
      if (path == "/save" || path == "/wifi")
        return saveConfig(path == "/wifi");
      if (path == "/restart")
        return restartSoon();
      if (path == "/test") {
        Snapshot s;
        {
          Guard g;
          s = snap;
        }
        Page p{};
        p.kind = LOCAL_MSG;
        p.ric = cfg.ric;
        p.fn = 3;
        p.arrival = millis();
        snprintf(p.msg, sizeof p.msg, "%s DAPNET TEST", cfg.call);
        const char *blocked = filtersReady ? filters.check(webPattern,p.ric,p.msg) : "FILTER ERR";
        if (blocked) { reply(422,quoteJson(blocked)); return; }
        bool ok = cfg.tx && cfg.ric && s.ntp && s.radio && txSlots(s.mask, cfg.slotSelection) && s.q < 48 &&
                  xQueueSend(testQueue, &p, 0) == pdTRUE;
        reply(ok ? 200 : 409, ok ? "true" : "false");
        return;
      }
    }
    reply(404, "false");
  });
  web.begin();
  for (;;) {
    web.handleClient();
    delay(2);
  }
}
