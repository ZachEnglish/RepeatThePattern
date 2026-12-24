#include "create.h"

namespace rtp {

// ---------------------------------------------------------------- Paint

void Paint::begin(Ctx& x) {
  p_ = Picture();
  n_ = 0;
  if (x.keep.load("picture", &p_, sizeof p_)) n_ = kStars;  // show the last one; a press starts fresh
  at_ = x.now - 5000;
}

void Paint::tick(Ctx& x) {
  Mask m = x.in.chord();
  if (n_ >= kStars) {
    p_.draw(x.c);
    uint32_t t = x.now - at_;
    // Sparkles race over a finished picture, then settle to one now and then.
    int s = static_cast<int>(x.now / (t < 2500 ? 60 : 420) * 7 % kStars);
    x.c.set(s, heartColor(White));
    if (m && t > 1200) {
      p_ = Picture();
      n_ = 0;
      x.snd.tone(1319, 60);
    }
    return;
  }
  p_.draw(x.c);
  Mask held = x.in.unionSoFar();
  x.c.set(n_, held ? mixColor(held) : dim(kSoftWhite, pulse(x.now, 1000, 40, 255)));
  if (!m) return;
  p_.cell[n_++] = m;
  x.snd.chord(m, 140);
  if (n_ < kStars) return;
  x.keep.save("picture", &p_, sizeof p_);
  at_ = x.now;
  x.snd.win();
}

Hint Paint::hint() const { return Hint{static_cast<Mask>(n_ % 3 ? bit(n_ % kHearts) : 0b00011 << n_ % 4)}; }

// ---------------------------------------------------------------- MusicLoop

void MusicLoop::begin(Ctx& x) {
  if (!x.keep.load("music", beat_, sizeof beat_)) {
    static constexpr uint8_t kStart[kRows] = {0b00001, 0b00100, 0b01000, 0b00100};
    for (int i = 0; i < kRows; i++) beat_[i] = kStart[i];
  }
  row_ = kRows - 1;
  at_ = x.now;
  dirty_ = false;
}

void MusicLoop::tick(Ctx& x) {
  uint32_t beat = x.set.speed == 0 ? 620 : x.set.speed == 1 ? 460 : 320;
  if (x.now - at_ >= beat) {
    at_ += beat;
    if (x.now - at_ > beat) at_ = x.now;
    row_ = (row_ + 1) % kRows;
    if (row_ == 0 && dirty_) x.keep.save("music", beat_, sizeof beat_), dirty_ = false;
    if (beat_[row_]) x.snd.chord(beat_[row_], static_cast<uint16_t>(beat * 4 / 5));
  }
  Mask d = x.in.down();
  if (d) {
    // A press late in a beat is meant for the next one.
    int r = x.now - at_ > beat * 3 / 5 ? (row_ + 1) % kRows : row_;
    beat_[r] ^= d;
    dirty_ = true;
    if (r == row_ && beat_[r] & d) x.snd.heart(firstHeart(d), 150);
  }
  x.c.clear();
  for (int r = 0; r < kRows; r++) {
    if (r == row_) x.c.row(r, dim(kSoftWhite, 60));
    x.c.rowMask(r, beat_[r], r == row_ ? 255 : 70);
  }
}

// ---------------------------------------------------------------- ColorPotions

void ColorPotions::brew(Ctx& x) {
  // Only mixes that look clearly different from each other and from the plain hearts.
  static constexpr Mask kMix[] = {0b00011, 0b01001, 0b10001, 0b01100, 0b10010, 0b00110};
  Mask before = goal_;
  int most = score_ < 4 ? 3 : 6;
  do goal_ = kMix[x.rng.below(most)];
  while (goal_ == before);
  phase_ = Ask;
  got_ = 0;
  at_ = x.now;
}

void ColorPotions::reset(Ctx& x) {
  score_ = misses_ = 0;
  brew(x);
}

void ColorPotions::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  // The wish on top, the cauldron below.
  int lv = pulse(x.now, 1800, 140, 230);
  for (int c = 1; c < 4; c++) x.c.set(0, c, dim(mixColor(goal_), lv)), x.c.set(1, c, dim(mixColor(goal_), lv));
  Mask m = phase_ == Ask ? x.in.unionSoFar() : got_;
  if (m) {
    x.c.row(3, dim(mixColor(m), 200));
    for (int c = 0; c < kHearts; c++)
      if (m & bit(c)) x.c.set(3, c, heartColor(c));
  }
  if (phase_ == Ask) {
    got_ = x.in.chord();
    if (countBits(got_) < 2) return;  // one heart alone is just looking
    at_ = x.now;
    if (got_ == goal_) score_++, phase_ = Yes, x.snd.good();
    else misses_++, phase_ = No, x.snd.miss();
    return;
  }
  if (phase_ == Yes) {
    for (int i = 0; i < 4; i++) x.c.set(static_cast<int>((x.now / 90 + i * 7) % kStars), mixColor(goal_));
  } else if (t > 700) {
    x.c.row(3, kOff);  // show what it should have been
    x.c.rowMask(3, goal_, blink(x.now, 400) ? 255 : 60);
  }
  if (t < (phase_ == Yes ? 1000u : 2600u)) return;
  if (misses_ >= 3) return finish(x, false, score_);
  if (score_ >= 20) return finish(x, true, score_);
  brew(x);
}

Hint ColorPotions::want() const {
  Hint h;
  if (phase_ == Ask) h.mask = goal_;
  return h;
}

// ---------------------------------------------------------------- Secret Letters

// Bit 0 is red, then blue, green, yellow, white. The commonest letters have the easiest sets:
// E T A O I are single hearts, the next ten are pairs, the rest are threes and one four.
const Mask kLetterCode[kLetters] = {
    /*A*/ 0b00100, /*B*/ 0b10011, /*C*/ 0b10010, /*D*/ 0b01100, /*E*/ 0b00001, /*F*/ 0b00111, /*G*/ 0b01011,
    /*H*/ 0b10001, /*I*/ 0b10000, /*J*/ 0b10110, /*K*/ 0b11001, /*L*/ 0b01010, /*M*/ 0b11100, /*N*/ 0b00011,
    /*O*/ 0b01000, /*P*/ 0b01101, /*Q*/ 0b11010, /*R*/ 0b01001, /*S*/ 0b00110, /*T*/ 0b00010, /*U*/ 0b11000,
    /*V*/ 0b10101, /*W*/ 0b01110, /*X*/ 0b01111, /*Y*/ 0b10100, /*Z*/ 0b00101};

char letterOf(Mask m) {
  if (m == kLetterSpace) return ' ';
  if (m == kLetterHeart) return '*';
  for (int i = 0; i < kLetters; i++)
    if (kLetterCode[i] == m) return static_cast<char>('A' + i);
  return 0;
}

static void drawLetter(Canvas& c, int row, Mask m, int level) {
  if (m == kLetterSpace) c.row(row, dim(kSoftWhite, level / 3));
  else if (m == kLetterHeart) c.row(row, dim(kPink, level));
  else c.rowMask(row, m, level);
}

void WordPad::read(Ctx& x, const Word& w) {
  w_ = w;
  if (w_.n > kMaxWord) w_.n = kMaxWord;
  reading_ = true;
  at_ = -1;
  since_ = x.now;
}

bool WordPad::tick(Ctx& x) {
  x.c.clear();
  Mask m = x.in.chord();
  if (reading_) {
    // One letter fills the board; any press turns the page, so there is time to look it up.
    if (at_ < 0) {
      int k = static_cast<int>((x.now - since_) / 80);
      if (k < kStars) x.c.set(k, kPink);
      else at_ = 0, x.snd.chord(w_.letter[0]);
      return false;
    }
    if (at_ < w_.n) {
      drawLetter(x.c, 1, w_.letter[at_], 255);
      drawLetter(x.c, 2, w_.letter[at_], 255);
      if (at_ < kHearts * 2) x.c.set(at_ < kHearts ? 0 : 3, at_ % kHearts, dim(kSoftWhite, 70));
    }
    if (!m) return false;
    at_++;
    if (at_ < w_.n) {
      x.snd.chord(w_.letter[at_]);
      return false;
    }
    x.snd.good();
    reading_ = false;
    w_ = Word();
    return true;
  }
  // Typing: the newest letters scroll up from the bottom.
  int top = w_.n - (kRows - 1) > 0 ? w_.n - (kRows - 1) : 0;
  for (int i = top; i < w_.n; i++) drawLetter(x.c, i - top, w_.letter[i], 130);
  int row = w_.n - top;
  Mask held = x.in.unionSoFar();
  if (held) x.c.rowMask(row, held);
  else x.c.row(row, dim(kSoftWhite, pulse(x.now, 1300, 15, 80)));
  if (x.now - noAt_ < 250 && noAt_) x.c.row(row, dim(heartColor(Red), 60));
  if (!m) return false;
  if (m == kLetterDone) return w_.n > 0;
  if (m == kLetterErase) {
    if (w_.n) w_.n--;
    x.snd.tone(784, 60);
  } else if (letterOf(m) && w_.n < kMaxWord) {
    w_.letter[w_.n++] = m;
    x.snd.chord(m);
  } else {
    noAt_ = x.now;
    x.snd.tone(392, 90);
  }
  return false;
}

void SecretLetters::begin(Ctx& x) {
  pad_.clear();
  Word w;
  if (x.keep.load("word", &w, sizeof w) && w.n && w.n <= kMaxWord) pad_.read(x, w);  // the last word is still there
}

void SecretLetters::tick(Ctx& x) {
  bool was = pad_.reading();
  if (!pad_.tick(x) || was) return;
  Word w = pad_.word();
  x.keep.save("word", &w, sizeof w);
  x.snd.win();
  pad_.read(x, w);
}

Hint SecretLetters::hint() const {
  if (pad_.reading()) return Hint{bit(Red)};
  static constexpr char kSay[] = "UNICORN";
  return Hint{pad_.word().n < 7 ? kLetterCode[kSay[pad_.word().n] - 'A'] : kLetterDone};
}

// ---------------------------------------------------------------- NightLight

void NightLight::begin(Ctx& x) {
  start_ = x.now;
  mood_ = Yellow;
  done_ = false;
}

void NightLight::tick(Ctx& x) {
  static constexpr uint32_t kMinutes = 15;
  static constexpr Color kMood[kHearts][2] = {{{160, 20, 0, 10}, {200, 60, 0, 0}},
                                              {{20, 0, 120, 0}, {0, 40, 120, 20}},
                                              {{0, 90, 20, 10}, {40, 90, 0, 0}},
                                              {{180, 60, 0, 20}, {140, 20, 10, 40}},
                                              {{60, 10, 0, 90}, {120, 10, 40, 30}}};
  int h = firstHeart(x.in.down());
  if (h >= 0) mood_ = h, start_ = x.now;  // a press starts the evening again
  uint32_t t = x.now - start_, all = kMinutes * 60000;
  if (t >= all) {
    done_ = true;
    x.c.clear();
    return;
  }
  int level = 150 - static_cast<int>(t / 1000 * 145 / (all / 1000));
  for (int i = 0; i < kStars; i++) {
    int k = wave(x.now + static_cast<uint32_t>(i * 7919 % 9000), 9000);
    Color a = kMood[mood_][0], b = kMood[mood_][1];
    auto mix = [k](int p, int q) { return static_cast<uint8_t>(p + (q - p) * k / 255); };
    x.c.set(i, dim({mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b), mix(a.w, b.w)}, level));
  }
}

// ---------------------------------------------------------------- StarSignMaker

void StarSignMaker::begin(Ctx& x) {
  if (!x.keep.load("sign", &s_, sizeof s_)) s_ = StarSign();
  phase_ = Color2;
  last_ = -1;
  at_ = x.now;
}

void StarSignMaker::tick(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  if (phase_ == Color2) {
    Mask held = x.in.unionSoFar();
    Color c = mixColor(held ? held : s_.color);
    // A big star shape in the chosen color.
    for (int s : {2, 6, 7, 8, 11, 12, 13, 17}) x.c.set(s, dim(c, pulse(x.now, 1400, 110, 255)));
    if (!held)  // hint: two hearts together
      x.c.set(3, static_cast<int>(x.now / 500 % 4), kSoftWhite), x.c.set(3, static_cast<int>(x.now / 500 % 4) + 1, kSoftWhite);
    Mask m = x.in.chord();
    if (countBits(m) == 2) {
      s_.color = m;
      phase_ = Tune;
      at_ = x.now;
      x.snd.good();
    } else if (m) {
      x.snd.tone(392, 80);
    }
  } else if (phase_ == Tune) {
    // Each heart plays a tune; the same heart again keeps it.
    for (int c = 0; c < kHearts; c++) {
      int lift = static_cast<int>((x.now / 180 + c) % 3);
      x.c.set(3, c, dim(heartColor(c), 150));
      x.c.set(2 - lift, c, dim(mixColor(s_.color), c == last_ ? 255 : 60));
    }
    int h = firstHeart(x.in.down());
    if (h < 0) return;
    if (h == last_) {
      s_.tune = static_cast<uint8_t>(h);
      x.keep.save("sign", &s_, sizeof s_);
      phase_ = Done;
      at_ = x.now;
    }
    last_ = h;
    x.snd.signTune(h);
  } else {
    int k = static_cast<int>(t / 70);
    for (int i = 0; i < kStars && i < k; i++) x.c.set(i, dim(mixColor(s_.color), pulse(x.now + i * 90, 900, 60, 255)));
    if (x.in.chord() && t > 800) begin(x);
  }
}

Hint StarSignMaker::hint() const {
  if (phase_ == Color2) return Hint{0b10001};
  if (phase_ == Tune) return Hint{bit(Green)};
  return Hint{bit(Red)};
}

// ---------------------------------------------------------------- FriendsSky

void FriendsSky::begin(Ctx& x) {
  if (!x.keep.load("friends", &b_, sizeof b_)) b_ = FriendBook();
  picked_ = -1;
  at_ = x.now;
}

void FriendsSky::tick(Ctx& x) {
  x.c.clear();
  int n = 0;
  for (int i = 0; i < kStars; i++) {
    if (!b_.f[i].id) continue;
    n++;
    int lv = i == picked_ && x.now - at_ < 1500 ? 255 : pulse(x.now + i * 777, 2600, 40, 170);
    x.c.set(i, dim(mixColor(b_.f[i].color), lv));
  }
  if (!n) {  // an empty sky waiting for friends
    int s = static_cast<int>(x.now / 600 * 13 % kStars);
    x.c.set(s, dim(kSoftWhite, pulse(x.now, 600, 0, 200)));
    return;
  }
  // Tapping a heart visits the friends in that column one after another.
  int h = firstHeart(x.in.down());
  if (h < 0) return;
  int from = picked_ >= 0 && picked_ % kHearts == h ? picked_ / kHearts : kRows - 1;
  for (int k = 1; k <= kRows; k++) {
    int s = star((from + k) % kRows, h);
    if (!b_.f[s].id) continue;
    picked_ = s;
    at_ = x.now;
    x.snd.signTune(b_.f[s].tune % kSignTunes);
    return;
  }
}

}  // namespace rtp
