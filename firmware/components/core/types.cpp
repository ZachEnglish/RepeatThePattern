#include "types.h"

namespace rtp {

static constexpr Color kHeart[kHearts] = {
    {255, 0, 0, 0}, {0, 0, 255, 0}, {0, 220, 0, 0}, {255, 140, 0, 0}, {0, 0, 0, 255}};

Color heartColor(int heart) { return heart >= 0 && heart < kHearts ? kHeart[heart] : kOff; }

Color mixColor(Mask m) {
  m &= kAllHearts;
  constexpr Mask R = bit(Red), B = bit(Blue), G = bit(Green), Y = bit(Yellow), W = bit(White);
  // Mixed like paint where that is what a child expects, not like light.
  switch (m) {
    case 0: return kOff;
    case R | B: return kPurple;
    case R | G: return {200, 60, 20, 0};       // copper
    case R | Y: return {255, 55, 0, 0};        // orange
    case R | W: return kPink;
    case B | G: return {0, 170, 150, 0};       // teal
    case B | Y: return {110, 60, 200, 60};     // lavender
    case B | W: return {0, 90, 255, 70};       // sky
    case G | Y: return {120, 220, 0, 0};       // lime
    case G | W: return {0, 200, 60, 90};       // mint
    case Y | W: return {200, 110, 0, 170};     // cream
    default: break;
  }
  int n = countBits(m), r = 0, g = 0, b = 0, w = 0;
  if (n == 1) return kHeart[firstHeart(m)];
  for (int i = 0; i < kHearts; i++) {
    if (!(m & bit(i))) continue;
    r += kHeart[i].r, g += kHeart[i].g, b += kHeart[i].b, w += kHeart[i].w;
  }
  return {static_cast<uint8_t>(r / n), static_cast<uint8_t>(g / n), static_cast<uint8_t>(b / n),
          static_cast<uint8_t>(w / n)};
}

int wave(uint32_t now, uint32_t periodMs) {
  if (periodMs < 2) return 255;
  int t = static_cast<int>((now % periodMs) * 510 / periodMs);
  if (t > 255) t = 510 - t;
  // smoothstep, so it eases in and out
  return t * t * (765 - 2 * t) / (255 * 255);
}

}  // namespace rtp
