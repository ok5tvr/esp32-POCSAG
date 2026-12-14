#pragma once
#include <stdint.h>

enum class OledPhase { Info, Fish, Off };
constexpr uint32_t infoMs = 60000u;
constexpr uint32_t fishMs = 180000u;
inline OledPhase oledPhase(uint32_t now, uint32_t awakeAt) {
  const uint32_t age = now - awakeAt;
  if (age < infoMs) return OledPhase::Info;
  return age < infoMs + fishMs ? OledPhase::Fish : OledPhase::Off;
}

struct FishPose {
  int x, y;
  bool right;
};

// Seven 6x8 cells, with a one-pixel margin at either end of the tank.
inline FishPose fishPose(uint32_t elapsed) {
  const unsigned step = elapsed / 90;
  const int horizontal = step % 168;
  const int vertical = (step + 27) % 106;
  return {1 + (horizontal < 84 ? horizontal : 168 - horizontal),
          1 + (vertical < 53 ? vertical : 106 - vertical), horizontal < 84};
}
