// Basic shapes shared by everything: hearts (buttons), stars (lights) and colors.
#pragma once
#include <cstddef>
#include <cstdint>

namespace rtp {

constexpr int kHearts = 5;
constexpr int kRows = 4;
constexpr int kStars = kHearts * kRows;

// One bit per heart, bit 0 = leftmost.
using Mask = uint8_t;
constexpr Mask kAllHearts = 0x1F;

enum Heart : uint8_t { Red, Blue, Green, Yellow, White };

constexpr Mask bit(int heart) { return static_cast<Mask>(1u << heart); }
constexpr int star(int row, int col) { return row * kHearts + col; }

inline int countBits(Mask m) {
  int n = 0;
  for (; m; m &= m - 1) n++;
  return n;
}
// Index of the lowest set bit, or -1.
inline int firstHeart(Mask m) {
  for (int i = 0; i < kHearts; i++)
    if (m & bit(i)) return i;
  return -1;
}

struct Color {
  uint8_t r = 0, g = 0, b = 0, w = 0;
  bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && w == o.w; }
  bool operator!=(const Color& o) const { return !(*this == o); }
  bool lit() const { return r | g | b | w; }
};

// level 0..255
inline Color dim(Color c, int level) {
  if (level < 0) level = 0;
  if (level > 255) level = 255;
  auto s = [level](uint8_t v) { return static_cast<uint8_t>((v * level + 127) / 255); };
  return {s(c.r), s(c.g), s(c.b), s(c.w)};
}

constexpr Color kOff{};
constexpr Color kGold{255, 120, 0, 25};
constexpr Color kPurple{150, 0, 220, 0};
constexpr Color kPink{255, 20, 90, 40};
constexpr Color kSoftWhite{0, 0, 0, 40};

// The color of one heart.
Color heartColor(int heart);
// The color made by a set of hearts: a single heart, a mixed pair, or an average of three or more.
Color mixColor(Mask m);

// Smooth 0..255..0 wave.
int wave(uint32_t now, uint32_t periodMs);
// wave() scaled between lo and hi.
inline int pulse(uint32_t now, uint32_t periodMs, int lo, int hi) {
  return lo + (hi - lo) * wave(now, periodMs) / 255;
}
inline bool blink(uint32_t now, uint32_t periodMs) { return now % periodMs < periodMs / 2; }

class Rng {
 public:
  explicit Rng(uint32_t seed = 1) { reseed(seed); }
  void reseed(uint32_t seed) { s_ = seed ? seed : 0x9E3779B9u; }
  uint32_t next() {
    s_ ^= s_ << 13;
    s_ ^= s_ >> 17;
    s_ ^= s_ << 5;
    return s_;
  }
  // 0 .. n-1
  int below(int n) { return n <= 1 ? 0 : static_cast<int>((next() >> 8) % static_cast<uint32_t>(n)); }
  bool chance(int percent) { return below(100) < percent; }

 private:
  uint32_t s_ = 1;
};

class Canvas {
 public:
  Color px[kStars];
  void clear() { fill(kOff); }
  void fill(Color c) {
    for (auto& p : px) p = c;
  }
  void set(int i, Color c) {
    if (i >= 0 && i < kStars) px[i] = c;
  }
  void set(int row, int col, Color c) {
    if (row >= 0 && row < kRows && col >= 0 && col < kHearts) px[star(row, col)] = c;
  }
  void column(int col, Color c) {
    for (int r = 0; r < kRows; r++) set(r, col, c);
  }
  void row(int r, Color c) {
    for (int col = 0; col < kHearts; col++) set(r, col, c);
  }
  // One star per heart in the mask, each in its own color.
  void rowMask(int r, Mask m, int level = 255) {
    for (int col = 0; col < kHearts; col++)
      if (m & bit(col)) set(r, col, dim(heartColor(col), level));
  }
  void scale(int level) {
    for (auto& p : px) p = dim(p, level);
  }
};

}  // namespace rtp
