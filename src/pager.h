#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct Page {
  unsigned ric, fn, id;
  uint8_t kind;
  bool numeric;
  char msg[241];
  uint32_t arrival;
};
inline int hexDigit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}
inline uint16_t slotMask(const char *s) {
  uint16_t mask = 0;
  for (; *s; s++) {
    int n = hexDigit(*s);
    if (n < 0)
      return 0;
    mask |= 1u << n;
  }
  return mask;
}
// Zero is automatic. A local selection can only narrow the server grant.
inline uint16_t txSlots(uint16_t assigned, uint32_t selection) {
  return selection ? uint16_t(assigned & selection) : assigned;
}
inline bool allowed(uint64_t ms, uint16_t mask, unsigned bytes) {
  unsigned phase = ms % 6400;
  return (mask & (1u << ((ms / 6400) % 16))) && phase >= 200 &&
         phase + (bytes * 20 + 2) / 3 + 300 < 6400;
}
inline bool parsePage(const char *s, Page &p) {
  if (strncmp(s, "6:1:", 4) && strncmp(s, "5:1:", 4))
    return false;
  p.numeric = *s == '5';
  s += 4;
  p.ric = 0;
  if (hexDigit(*s) < 0)
    return false;
  while (hexDigit(*s) >= 0) {
    p.ric = p.ric * 16 + hexDigit(*s++);
    if (p.ric > 0x1fffff)
      return false;
  }
  if (*s != ':' || s[1] < '0' || s[1] > '3' || s[2] != ':')
    return false;
  p.fn = s[1] - '0';
  s += 3;
  if (strlen(s) > 240)
    return false;
  for (auto t = s; *t; t++)
    if ((unsigned char)*t > 127 ||
        (p.numeric && !strchr("0123456789*U -][", *t)))
      return false;
  strcpy(p.msg, s);
  return true;
}
inline uint32_t bch(uint32_t word) {
  uint32_t r = word;
  for (int i = 31; i >= 11; --i)
    if (r & (1u << i))
      r ^= 0x769u << (i - 10);
  word |= r;
  return word | __builtin_parity(word);
}
struct Frame {
  uint8_t bytes[820];
  unsigned n;
  void put(uint32_t v) {
    for (int i = 24; i >= 0; i -= 8)
      bytes[n++] = v >> i;
  }
  void encode(const Page &p) {
    n = 0;
    for (int i = 0; i < 18; i++)
      put(0xaaaaaaaa);
    unsigned width = p.numeric ? 4 : 7, bits = strlen(p.msg) * width, pos = 0;
    bool address = false;
    do {
      put(0x7cd215d8);
      for (unsigned i = 0; i < 16; i++) {
        if (!address && i == 2 * (p.ric & 7)) {
          put(bch(((p.ric >> 3) << 13) | (p.fn << 11)));
          address = true;
        } else if (address && pos < bits) {
          uint32_t w = 1;
          for (int j = 0; j < 20; j++, pos++) {
            unsigned val = 0;
            if (pos < bits) {
              const char *digits = "0123456789*U -][";
              char c = p.msg[pos / width];
              val = p.numeric ? strchr(digits, c) - digits : c;
            } else if (p.numeric)
              val = 12;
            w = (w << 1) | ((val >> (pos % width)) & 1);
          }
          put(bch(w << 11));
        } else
          put(0x7a89c197);
      }
    } while (pos < bits);
  }
};
