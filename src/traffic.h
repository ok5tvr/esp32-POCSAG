#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

enum Kind {OTHER, CLOCK_MSG, IDENT, DX, PERSONAL, LOCAL_MSG, WEATHER_MSG, ALERT_MSG};
inline Kind classify(unsigned ric, const char *msg, unsigned own) {
  if (ric==8) return IDENT;
  if (ric==2504 || !strncmp(msg,"XTIME=",6) || !strncmp(msg,"YYYYMMDDHHMMSS",14)) return CLOCK_MSG;
  if (ric==1004 || !strncmp(msg,"DX de ",6) || !strncmp(msg,"DX DE ",6)) return DX;
  return own && ric==own ? PERSONAL : OTHER;
}

struct Traffic {
  // 96 quarter-hour bins. Index 32 collects overflow, preserving totals.
  struct Bin {
    uint32_t stamp;
    uint16_t in[33], out[33], duration[16], failed, filtered, local;
  } bins[96];
  uint32_t keys[32], last[32];
  Bin &current(unsigned sec) {
    unsigned t=sec/900+1;
    Bin &b=bins[t%96];
    if (b.stamp!=t) { b=Bin{}; b.stamp=t; }
    return b;
  }
  unsigned index(unsigned ric,unsigned sec) {
    unsigned t=sec/900+1, freeIndex=32;
    for(unsigned i=0;i<32;i++) {
      if(last[i] && keys[i]==ric){last[i]=t;return i;}
      if(!last[i] || t-last[i]>=96) freeIndex=i;
    }
    if(freeIndex<32){keys[freeIndex]=ric;last[freeIndex]=t;}
    return freeIndex;
  }
  void incoming(unsigned sec,unsigned ric,bool local) {
    auto &b=current(sec);
    if(local) b.local++;
    else b.in[index(ric,sec)]++;
  }
  void sent(unsigned sec,unsigned ric,unsigned slot,unsigned bytes) {
    auto &b=current(sec);
    b.out[index(ric,sec)]++;
    // Milliseconds of encoded POCSAG at 1200 bit/s. A slot occurs at most
    // nine times per 15 min, so its accumulated airtime fits in uint16_t.
    b.duration[slot]+=(bytes*20+2)/3;
  }
  struct Summary {
    unsigned ric[32], in[33], out[33], duration[16], hours[24], failed, filtered, local, rx, tx;
  };
  void summarize(unsigned sec, Summary &s) const {
    s=Summary{};
    memcpy(s.ric,keys,sizeof keys);
    for(const auto &b:bins) {
      unsigned age=sec/900+1-b.stamp;
      if(!b.stamp || age>=96) continue;
      s.failed+=b.failed; s.filtered+=b.filtered; s.local+=b.local;
      for(unsigned i=0;i<16;i++) s.duration[i]+=b.duration[i];
      for(unsigned i=0;i<33;i++){
        s.in[i]+=b.in[i]; s.rx+=b.in[i];
        s.out[i]+=b.out[i]; s.tx+=b.out[i]; s.hours[23-age/4]+=b.out[i];
      }
    }
  }
};
