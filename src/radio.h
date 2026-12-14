#pragma once
#include "state.h"
#include <SPI.h>
namespace rf {
constexpr int cs = 18, rst = 23;
uint8_t reg(uint8_t a, uint8_t v = 0) {
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(cs, LOW);
  SPI.transfer(a);
  uint8_t b = SPI.transfer(v);
  digitalWrite(cs, HIGH);
  SPI.endTransaction();
  return b;
}
void wr(uint8_t a, uint8_t v) { reg(a | 128, v); }
bool init() {
  pinMode(cs, OUTPUT);
  digitalWrite(cs, HIGH);
  pinMode(rst, OUTPUT);
  digitalWrite(rst, LOW);
  delay(2);
  digitalWrite(rst, HIGH);
  delay(12);
  if (reg(0x42) != 0x12)
    return false;
  wr(1, 8);
  delay(2);
  wr(1, 9);
  delay(3); // LF, FSK standby
  wr(2, 0x68);
  wr(3, 0x2b); // 32 MHz / 26667
  wr(4, 0);
  wr(5, 74); // +/-4517 Hz
  if (!validChannel(cfg.channelHz, cfg.offset)) return false;
  uint32_t f = frfWord(cfg.channelHz, cfg.offset);
  wr(6, f >> 16);
  wr(7, f >> 8);
  wr(8, f);
  wr(9, 0x80 | (cfg.power - 2)); // PA_BOOST
  wr(0x25, 0);
  wr(0x26, 0);
  wr(0x27, 0); // preamble and sync supplied in payload
  wr(0x30, 0);
  wr(0x35, 0x80 | 24); // fixed length, no CRC, FIFO threshold
  return (reg(1) & 0x87) == 1;
}
bool send(const Frame &f) {
  wr(0x31, 0x40 | (f.n >> 8));
  wr(0x32, f.n);
  unsigned sent = 0;
  auto fill = [&](unsigned count) {
    while (count-- && sent < f.n)
      wr(0, f.bytes[sent++] ^ (cfg.invert ? 255 : 0));
  };
  fill(48);
  uint32_t start = millis();
  wr(1, 11);
  bool ok = false;
  while (millis() - start < (f.n * 20 + 2) / 3 + 120) {
    uint8_t flags = reg(0x3f);
    if (flags & 0x10)
      break;
    if (flags & 8) {
      ok = sent == f.n;
      break;
    }
    if (sent < f.n) {
      if (flags & 0x40)
        break;
      if (!(flags & 0x20))
        fill(32);
    }
    delay(1);
  }
  wr(1, 9);
  if (!ok)
    init();
  return ok;
}
} // namespace rf
