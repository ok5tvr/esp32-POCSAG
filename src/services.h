#pragma once
#include "traffic.h"
#include "beacon.h"
#include <new>
struct ServiceOptions {
  bool aprs, home;
  char call[10], pass[6], key[33];
  double lat, lon;
  unsigned minutes;
} opt{};
Traffic *traffic;
unsigned uptimeSec(){return unsigned(esp_timer_get_time()/1000000);}
String groupList, weatherText, alertText;
unsigned groupAt, weatherAt, alertAt;
std::atomic<unsigned> beaconAt(0);
std::atomic<int> aprsStatus(0);

void loadServices() {
  traffic=new(std::nothrow) Traffic{};
  if (!traffic) Serial.println("Not enough memory for traffic statistics");
  if (prefs.isKey("services") && prefs.getBytesLength("services")==sizeof opt)
    prefs.getBytes("services",&opt,sizeof opt);
  if (!opt.key[0]) (randomKey()+randomKey()).toCharArray(opt.key,sizeof opt.key);
  if (!opt.minutes) opt.minutes=30;
}
bool readyForBeacon(){
  Guard g;
  return cfg.tx && snap.ntp && snap.radio && snap.tcp && txSlots(snap.mask,cfg.slotSelection)
      && !restartPending && !updating && !apVisible() && filtersReady;
}
bool sendBeacon(){
  WiFiClient client;
  if (!client.connect("rotate.aprs2.net",14580,4000)) return false;
  client.printf("user %s pass %s vers OK5TVR 0.4.0\r\n",opt.call,opt.pass);
  uint32_t start=millis();
  char response[256];
  unsigned n=0;
  while (client.connected() && millis()-start<10000) {
    int c=client.read();
    if(c<0){delay(20);continue;}
    if(c=='\r') continue;
    if(c!='\n'){if(n<sizeof response-1) response[n++]=char(c);continue;}
    response[n]=0;n=0;
    if(strncmp(response,"# logresp ",10)) continue;
    if(!verifiedLogin(response,opt.call)||!readyForBeacon())return false;
    char data[160];
    packet(data,sizeof data,opt.call,opt.lat,opt.lon,cfg.channelHz);
    bool ok=client.println(data)==strlen(data)+2;
    delay(500);
    client.stop();
    return ok;
  }
  return false;
}
void aprsWorker(void*){
  for(;;){
    delay(5000);
    if(!readyForBeacon()) continue;
    bool ok=sendBeacon();
    if(ok) beaconAt=uptimeSec();
    aprsStatus=ok?1:-1;
    note(ok?"APRS-IS sent":"APRS-IS failed");
    delay(ok?opt.minutes*60000UL:300000UL);
  }
}
