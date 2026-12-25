#include "quick.h"

namespace rtp {

// ---------------------------------------------------------------- FallingStars

namespace {
struct TuneNote {
  uint8_t beat;  // in half beats from the start
  uint8_t heart;
  uint16_t hz;
};
// Traditional tunes. Higher notes sit further right.
constexpr TuneNote kTwinkle[] = {
    {0, 0, 1047},  {2, 0, 1047},  {4, 3, 1568},  {6, 3, 1568},  {8, 4, 1760},  {10, 4, 1760}, {12, 3, 1568},
    {16, 2, 1397}, {18, 2, 1397}, {20, 2, 1319}, {22, 2, 1319}, {24, 1, 1175}, {26, 1, 1175}, {28, 0, 1047},
    {32, 3, 1568}, {34, 3, 1568}, {36, 2, 1397}, {38, 2, 1397}, {40, 2, 1319}, {42, 2, 1319}, {44, 1, 1175}};
constexpr TuneNote kOde[] = {
    {0, 2, 1319},  {2, 2, 1319},  {4, 3, 1397},  {6, 4, 1568},  {8, 4, 1568},  {10, 3, 1397}, {12, 2, 1319},
    {14, 1, 1175}, {16, 0, 1047}, {18, 0, 1047}, {20, 1, 1175}, {22, 2, 1319}, {24, 2, 1319}, {27, 1, 1175},
    {28, 1, 1175}, {32, 2, 1319}, {34, 2, 1319}, {36, 3, 1397}, {38, 4, 1568}, {40, 4, 1568}, {42, 3, 1397},
    {44, 2, 1319}, {46, 1, 1175}, {48, 0, 1047}, {50, 0, 1047}, {52, 1, 1175}, {54, 2, 1319}, {56, 1, 1175},
    {59, 0, 1047}, {60, 0, 1047}};
constexpr TuneNote kMary[] = {
    {0, 2, 1319},  {2, 1, 1175},  {4, 0, 1047},  {6, 1, 1175},  {8, 2, 1319},  {10, 2, 1319}, {12, 2, 1319},
    {16, 1, 1175}, {18, 1, 1175}, {20, 1, 1175}, {24, 2, 1319}, {26, 4, 1568}, {28, 4, 1568}, {32, 2, 1319},
    {34, 1, 1175}, {36, 0, 1047}, {38, 1, 1175}, {40, 2, 1319}, {42, 2, 1319}, {44, 2, 1319}, {46, 2, 1319},
    {48, 1, 1175}, {50, 1, 1175}, {52, 2, 1319}, {54, 1, 1175}, {56, 0, 1047}};
constexpr struct {
  const TuneNote* n;
  int count;
} kSongs[] = {{kTwinkle, 21}, {kOde, 30}, {kMary, 26}};
constexpr int kSongCount = 3;
constexpr int kFallMisses = 5;
}  // namespace

void FallingStars::startSong(Ctx& x, int song) {
  song_ = song;
  first_ = 0;
  // beat_ is a half beat. Each lap through the songs is faster.
  static constexpr uint32_t kBase[] = {420, 330, 260, 330};
  beat_ = kBase[x.set.speed & 3] * 10 / (10 + static_cast<uint32_t>(laps_));
  zero_ = x.now + beat_ * 8;  // the first star lands after a full fall
}

void FallingStars::reset(Ctx& x) {
  score_ = misses_ = laps_ = 0;
  hitHeart_ = -1;
  missAt_ = 0;
  startSong(x, 0);
}

void FallingStars::play(Ctx& x) {
  now_ = x.now;
  x.c.clear();
  const auto& s = kSongs[song_];
  auto due = [&](int i) { return zero_ + s.n[i].beat * beat_; };
  uint32_t early = beat_ * 3 / 4, late = beat_ * 3 / 4;

  Mask d = x.in.down();
  if (d && first_ < s.count) {
    int h = firstHeart(d);
    uint32_t at = due(first_);
    // Pressing with nothing near does no harm; pressing the wrong heart lets the star go by.
    if (x.now + early >= at && h == s.n[first_].heart) {
      x.snd.tone(s.n[first_].hz, static_cast<uint16_t>(beat_ * 3 / 2));
      hitHeart_ = h, hitAt_ = x.now;
      score_++;
      first_++;
    }
  }
  if (first_ < s.count && static_cast<int32_t>(x.now - due(first_)) > static_cast<int32_t>(late)) {
    first_++;
    misses_++;
    missAt_ = x.now;
    x.snd.tone(330, 90);
    if (misses_ >= kFallMisses) return finish(x, false, score_ / 2);
  }
  if (first_ >= s.count && x.now - due(s.count - 1) < 100000u && x.now > due(s.count - 1) + beat_ * 4) {
    laps_++;
    if (laps_ >= 6) return finish(x, true, score_ / 2);
    x.snd.good();
    startSong(x, (song_ + 1) % kSongCount);
    return;
  }

  landAt_ = first_ < s.count ? due(first_) : 0;
  // A star is on the bottom row at the moment it is due and takes two half beats per row.
  for (int i = s.count - 1; i >= first_; i--) {
    int32_t away = static_cast<int32_t>(due(i) - x.now);
    int32_t perRow = static_cast<int32_t>(beat_) * 2;
    if (away > perRow * 3 + perRow / 2) continue;
    int row = away <= perRow / 2 ? 3 : 3 - (away + perRow / 2) / perRow;
    bool landing = away <= static_cast<int32_t>(early);
    x.c.set(row, s.n[i].heart, dim(heartColor(s.n[i].heart), landing ? 255 : 70 + row * 25));
  }
  if (hitHeart_ >= 0 && x.now - hitAt_ < 200)
    x.c.column(hitHeart_, dim(heartColor(hitHeart_), 200 - static_cast<int>(x.now - hitAt_)));
  if (missAt_ && x.now - missAt_ < 150) x.c.row(3, dim(heartColor(Red), 30));
}

Hint FallingStars::want() const {
  Hint h;
  if (landAt_ && now_ + 20 >= landAt_) h.mask = bit(kSongs[song_].n[first_].heart);
  return h;
}

// ---------------------------------------------------------------- FingerTwister

// Sets of hearts that mean something when held for two seconds are never asked for.
static bool reserved(Mask m) {
  return m == 0b10001 || m == 0b01010 || m == 0b01110 || m == 0b10101 || m == kAllHearts;
}

void FingerTwister::reset(Ctx& x) {
  score_ = misses_ = 0;
  goal_ = 0;
  rest_ = true;
  at_ = x.now;
}

void FingerTwister::change(Ctx& x) {
  Mask next = goal_;
  int most = score_ < 6 ? 2 : 3;
  for (int tries = 0; tries < 60; tries++) {
    Mask m = goal_ ^ bit(x.rng.below(kHearts));
    int n = countBits(m);
    if (n >= 1 && n <= most && !reserved(m)) {
      next = m;
      break;
    }
  }
  if (next == goal_) next = goal_ == bit(Red) ? bit(Blue) : bit(Red);  // always possible to go back to one
  Mask added = next & ~goal_;
  goal_ = next;
  if (added) x.snd.heart(firstHeart(added), 140);
  else x.snd.tone(880, 60);
  int quick = 3200 - score_ * 90 - x.set.speed % 3 * 300;
  limit_ = static_cast<uint32_t>(quick < 1100 ? 1100 : quick);
  at_ = x.now;
  matched_ = false;
}

void FingerTwister::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  if (rest_) {
    // Wait for empty hands, so every round starts the same way.
    x.c.row(3, dim(kSoftWhite, pulse(x.now, 1000, 20, 120)));
    if (t > 800 && !x.in.held()) {
      rest_ = false;
      goal_ = 0;
      change(x);
    }
    return;
  }
  Mask held = x.in.held();
  for (int c = 0; c < kHearts; c++) {
    bool want = goal_ & bit(c), have = held & bit(c);
    Color col = heartColor(c);
    if (want && have) x.c.column(c, col);
    else if (want) x.c.column(c, dim(col, pulse(x.now, 350, 20, 200)));     // press me
    else if (have) x.c.set(3, c, dim(col, blink(x.now, 160) ? 140 : 0));  // let go
  }
  if (held == goal_) {
    if (!matched_) matched_ = true, matchAt_ = x.now;
    if (x.now - matchAt_ > 350) {
      score_++;
      if (score_ >= 60) return finish(x, true, score_);
      change(x);
    }
    return;
  }
  matched_ = false;
  // Time left is a white line along the top.
  int left = kHearts - static_cast<int>(t * kHearts / limit_);
  for (int c = 0; c < left; c++)
    if (!(goal_ & bit(c))) x.c.set(0, c, dim(kSoftWhite, 90));
  if (t > limit_) {
    x.snd.miss();
    if (++misses_ >= 3) return finish(x, false, score_);
    rest_ = true;
    at_ = x.now;
  }
}

Hint FingerTwister::want() const {
  Hint h;
  h.live = true;
  h.mask = rest_ ? 0 : goal_;
  return h;
}

// ---------------------------------------------------------------- Rocket

// The path zigzags up from the bottom left.
static int pathStar(int i) {
  int row = kRows - 1 - i / kHearts, col = i % kHearts;
  if (i / kHearts % 2) col = kHearts - 1 - col;
  return star(row, col);
}

void Rocket::next(Ctx& x) {
  size_ = level_ < 4 ? 3 : level_ < 9 ? 2 : 1;
  target_ = 6 + x.rng.below(kStars - size_ - 6 + 1);
  int ms = 230 - level_ * 9 - x.set.speed % 3 * 25;
  stepMs_ = static_cast<uint32_t>(ms < 70 ? 70 : ms);
  phase_ = Ready;
  at_ = 0;
  t0_ = x.now;
}

void Rocket::reset(Ctx& x) {
  level_ = misses_ = 0;
  next(x);
}

void Rocket::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - t0_;
  for (int i = 0; i < size_; i++) x.c.set(pathStar(target_ + i), dim(kGold, pulse(x.now, 700, 60, 220)));
  switch (phase_) {
    case Ready:
      x.c.set(pathStar(0), dim(heartColor(White), pulse(x.now, 500, 40, 255)));
      if (x.in.down()) phase_ = Fly, t0_ = x.now, at_ = 0;
      break;
    case Fly: {
      int i = static_cast<int>(t / stepMs_);
      if (i != at_ && i < kStars) at_ = i, x.snd.tone(static_cast<uint16_t>(700 + i * 70), static_cast<uint16_t>(stepMs_));
      for (int k = 1; k < 4 && at_ - k >= 0; k++) x.c.set(pathStar(at_ - k), dim({255, 60, 0, 0}, 140 >> k));
      x.c.set(pathStar(at_), heartColor(White));
      bool offTheTop = i >= kStars;
      if (!x.in.held() || offTheTop) {
        bool hit = !offTheTop && at_ >= target_ && at_ < target_ + size_;
        phase_ = hit ? Landed : Missed;
        t0_ = x.now;
        if (hit) level_++, x.snd.good();
        else misses_++, x.snd.miss();
      }
      break;
    }
    case Landed:
      for (int i = 0; i < size_; i++) x.c.set(pathStar(target_ + i), heartColor(blink(x.now, 160) ? White : Green));
      if (t < 900) break;
      if (level_ >= 20) return finish(x, true, level_);
      next(x);
      break;
    case Missed:
      x.c.set(pathStar(at_), dim(heartColor(Red), blink(x.now, 200) ? 200 : 40));
      if (t < 1100) break;
      if (misses_ >= 3) return finish(x, false, level_);
      next(x);
      break;
  }
}

Hint Rocket::want() const {
  Hint h;
  h.live = true;
  h.mask = phase_ == Ready || (phase_ == Fly && at_ < target_) ? bit(Green) : 0;
  return h;
}

// ---------------------------------------------------------------- StarPop

void StarPop::spawn(Ctx& x) {
  heart_ = x.rng.below(x.set.colorCount());
  star_ = (star_ + 1 + x.rng.below(kStars - 1)) % kStars;
  int ms = 2000 - score_ * 35 - x.set.speed % 3 * 200;
  life_ = static_cast<uint32_t>(ms < 550 ? 550 : ms);
  t0_ = x.now;
  on_ = true;
}

void StarPop::reset(Ctx& x) {
  score_ = misses_ = 0;
  on_ = popped_ = false;
  gap_ = 700;
  t0_ = x.now;
}

void StarPop::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - t0_;
  if (!on_) {
    if (popped_ && t < 250) {  // a little burst around the popped star
      int r = star_ / kHearts, c = star_ % kHearts;
      Color col = dim(heartColor(heart_), 220 - static_cast<int>(t * 200 / 250));
      x.c.set(r, c, col), x.c.set(r - 1, c, col), x.c.set(r + 1, c, col), x.c.set(r, c - 1, col), x.c.set(r, c + 1, col);
    }
    if (t > gap_) spawn(x);
    return;
  }
  Mask d = x.in.down();
  bool hit = d & bit(heart_);
  if (hit) {
    score_++;
    x.snd.heart(heart_, 120);
    if (score_ >= 60) return finish(x, true, score_);
  } else if (d || t > life_) {
    misses_++;
    x.snd.miss();
    if (misses_ >= 3) return finish(x, false, score_);
  }
  if (hit || d || t > life_) {
    on_ = false;
    popped_ = hit;
    t0_ = x.now;
    gap_ = hit ? 300 + x.rng.below(400) : 900;
    return;
  }
  x.c.set(star_, dim(heartColor(heart_), 255 - static_cast<int>(t * 215 / life_)));
}

Hint StarPop::want() const {
  Hint h;
  if (on_) h.mask = bit(heart_);
  return h;
}

}  // namespace rtp
