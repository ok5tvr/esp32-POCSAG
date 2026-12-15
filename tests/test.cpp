#include "../src/traffic.h"
#include "../src/beacon.h"
#include <initializer_list>
#include "../src/frequency.h"
#include "../src/filters.h"
#include "../src/oled_timer.h"
#include "../src/wifi_status.h"
#include "../src/indicator.h"
#include "../src/pager.h"
#include <cassert>
uint32_t word(const Frame &f, int i) {
  uint32_t v = 0;
  for (int k = 0; k < 4; k++)
    v = v * 256 + f.bytes[4 * i + k];
  return v;
}
int main() {
  Traffic t{};
  Traffic::Summary totals;
  t.incoming(0,8,false);
  t.incoming(60,42,true);
  t.sent(62,42,12,150);
  t.summarize(86399,totals);
  assert(totals.rx==1 && totals.tx==1 && totals.local==1 && totals.duration[12]==1000);
  t.summarize(86400,totals);
  assert(!totals.rx && !totals.tx && !totals.local);
  for(unsigned i=0;i<50;i++) t.incoming(86401,i,false);
  t.summarize(86401,totals);
  assert(totals.rx==50 && totals.in[32]==18);
  assert(classify(8,"OK5TVR",0)==IDENT && classify(2504,"",0)==CLOCK_MSG);
  assert(classify(42,"test",42)==PERSONAL && classify(1004,"",0)==DX);
  assert(validAprsCall("OK5TVR-12") && !validAprsCall("OK5TVR-16"));
  assert(verifiedLogin("# logresp OK5TVR-12 verified, server","OK5TVR-12"));
  assert(!verifiedLogin("# logresp OK5TVR-12 unverified","OK5TVR-12"));
  char sample[160];
  packet(sample,sizeof sample,"OK5TVR-12",49.5,13.25,439987500);
  assert(strstr(sample,"!4930.00N/01315.00E]DAPNET POCSAG 1200 439.987500 MHz"));
  const auto granted = slotMask("048C");
  assert(txSlots(granted, 0) == granted);
  assert(txSlots(granted, slotMask("018")) == slotMask("08"));
  assert(!txSlots(granted, slotMask("1F")));
  assert(!txSlots(0, 0xffff));
  assert(!allowed(4*6400+200, txSlots(granted, slotMask("08")), 140));
  assert(allowed(8*6400+200, txSlots(granted, slotMask("08")), 140));
  uint32_t hz=0;
  assert(parseChannel("439,9875", 0, hz) && hz == defaultChannelHz);
  assert(frfWord(hz,0) == 7208755u);
  assert(parseChannel("433.123456", -3000, hz) && hz == 433123456u);
  assert(parseChannel("430", 0, hz) && hz == 430000000u);
  for (const char *bad : {"", "429.999999", "440", "435.", "433e0", "433.0000001", "433,1.2"})
    assert(!parseChannel(bad, 0, hz));
  assert(!parseChannel("439.999", 1000, hz));
  assert(!parseChannel("430", -1, hz));
  assert(hz == 430000000u);
  for (uint32_t start : {0u, UINT32_MAX-20000u}) {
    assert(oledPhase(start+59999u,start)==OledPhase::Info);
    assert(oledPhase(start+60000u,start)==OledPhase::Fish);
    assert(oledPhase(start+239999u,start)==OledPhase::Fish);
    assert(oledPhase(start+240000u,start)==OledPhase::Off);
    assert(oledPhase(start+240001u,start+240001u)==OledPhase::Info);
  }
  for (unsigned ms=0; ms<fishMs; ms+=90) {
    FishPose f=fishPose(ms);
    assert(f.x>=0 && f.x+42<=128 && f.y>=0 && f.y+8<=64);
  }
  assert(fishPose(0).right && !fishPose(84*90).right);
  TxFilters rules{};
  Pattern re;
  assert(!rules.check(re,8,"OK"));
  strcpy(rules.rics,"0000008,0000200,0000208,0000216,0000224,0002504,0004512");
  assert(!strcmp(rules.check(re,8,"OK"),"RIC"));
  assert(!strcmp(rules.check(re,2504,"OK"),"RIC"));
  strcpy(rules.block,"# comment\r\n^NAGIOS.*$\nBAD\nG[0-9]+");
  strcpy(rules.allow,"^(G|M|2).+$\n.*OK.*");
  assert(!rules.check(re,0,nullptr));
  assert(!strcmp(rules.check(re,42,"NAGIOS down"),"BLOCK"));
  assert(!strcmp(rules.check(re,42,"G12"),"BLOCK"));
  assert(!strcmp(rules.check(re,42,"BAD"),"BLOCK"));
  assert(!strcmp(rules.check(re,42,"MISSING"),"ALLOW"));
  assert(!strcmp(rules.check(re,42,"NOTOK"),"ALLOW"));
  assert(!rules.check(re,42,"M OK"));
  assert(!rules.check(re,42,"G12 OK"));
  assert(!rules.check(re,42,"2OK"));
  strcpy(rules.allow,"(a+)+b");
  assert(rules.check(re,42,"aaaaaaaaaaaaaaaaaaaaaa"));
  strcpy(rules.allow,"[abc");
  assert(rules.check(re,0,nullptr));
  strcpy(rules.rics,"2097152");
  assert(!strcmp(rules.check(re,0,nullptr),"INVALID RIC"));
  WifiPlan plan;
  assert(plan.step(15000, false, false, false, false) == WifiStep::Disconnect);
  assert(plan.step(15749, false, false, false, false) == WifiStep::Wait);
  assert(plan.step(15750, false, false, false, false) == WifiStep::Begin);
  assert(plan.step(60000, false, false, false, false) == WifiStep::StartAP);
  assert(plan.step(60001, false, false, true, true) == WifiStep::Wait);
  assert(plan.step(61000, true, true, true, true) == WifiStep::Wait);
  assert(plan.step(62000, true, true, true, false) == WifiStep::StopAP);
  assert(plan.step(63000, false, false, false, false) == WifiStep::Wait);
  assert(plan.step(122000, false, false, false, false) == WifiStep::StartAP);
  WifiPlan dhcp;
  assert(dhcp.step(17000, false, true, false, false) == WifiStep::Wait);
  assert(dhcp.step(45000, false, true, false, false) == WifiStep::Disconnect);
  assert(dhcp.step(45100, true, true, false, false) == WifiStep::Wait);
  assert(!dhcp.pending);
  assert(!retryWifi(14999, 0, false) && retryWifi(15000, 0, false));
  assert(!retryWifi(44999, 0, true) && retryWifi(45000, 0, true));
  assert(retryWifi(14999, UINT32_MAX, false));
  assert(!strcmp(wifiHint(201), "SSID not found"));
  assert(!strcmp(wifiHint(204), "Check key/WPA"));
  for (unsigned ms = 0; ms < 2000; ++ms) {
    assert(ledLevel(ms, true, true, false, true));
    assert(ledLevel(ms, false, true, false, true) == (ms < 80));
    assert(ledLevel(ms, false, true, false, false) == (ms % 1000 < 300));
    assert(ledLevel(ms, false, true, true, false) ==
           (ms < 100 || (ms >= 240 && ms < 340)));
    assert(ledLevel(ms, false, false, true, false) == (ms % 250 < 125));
  }
  assert(slotMask("048C") == 0x1111);
  assert(slotMask("0z") == 0);
  assert(!allowed(0, 1, 140) && allowed(200, 1, 140) && !allowed(6000, 1, 140));
  assert(!allowed(6600, 1, 140) && allowed(6600, 2, 140));
  assert(allowed(102600, 1, 140));
  assert(bch(0x7a89c197u & 0xfffff800) == 0x7a89c197);
  Page p{};
  assert(!parsePage("6:1:200000:3:A", p));
  assert(!parsePage("6:1:ff:4:A", p));
  assert(!parsePage("5:1:ff:0:a", p));
  assert(parsePage("6:1:3EC:3:A:B", p) && p.ric == 1004 &&
         !strcmp(p.msg, "A:B"));
  Frame f;
  f.encode(p);
  assert(f.n == 140 && word(f, 18) == 0x7cd215d8 && word(f, 26) == 0x7a89c197);
  assert(word(f, 27) >> 11 == ((125u << 2) | 3));
  assert((word(f, 28) >> 24) == 0xc1);
  assert(parsePage("5:1:9C8:0:193500 161018", p));
  f.encode(p);
  assert((word(f, 20) >> 27) == 0x18);
  for (int ric = 0; ric < 8; ric++)
    for (int n = 0; n <= 240; n++) {
      p.ric = ric;
      p.numeric = false;
      memset(p.msg, 'Z', n);
      p.msg[n] = 0;
      f.encode(p);
      assert(f.n <= sizeof f.bytes && (f.n - 72) % 68 == 0);
      for (unsigned i = 18; i < f.n / 4; i++)
        assert(!__builtin_parity(word(f, i)));
    }
  puts("PASS");
}
