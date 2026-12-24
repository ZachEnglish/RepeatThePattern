#include "think.h"

namespace rtp {

// ---------------------------------------------------------------- WhatComesNext

void WhatComesNext::reset(Ctx& x) {
  score_ = misses_ = 0;
  puzzle(x);
}

void WhatComesNext::puzzle(Ctx& x) {
  // Shapes get harder: AB, then ABC and AAB, then four-step ones.
  static constexpr uint8_t kShape[][5] = {{2, 0, 1},       {3, 0, 1, 2},    {3, 0, 0, 1},    {3, 0, 1, 1},
                                          {4, 0, 0, 1, 1}, {4, 0, 1, 0, 2}, {4, 0, 1, 2, 1}, {4, 0, 0, 0, 1},
                                          {4, 0, 1, 1, 2}, {4, 0, 0, 1, 2}};
  int top = score_ < 3 ? 1 : score_ < 7 ? 4 : 10;
  const uint8_t* s = kShape[x.rng.below(top)];
  uint8_t pick[kHearts] = {0, 1, 2, 3, 4};
  for (int i = kHearts - 1; i > 0; i--) {
    int j = x.rng.below(i + 1);
    uint8_t t = pick[i];
    pick[i] = pick[j], pick[j] = t;
  }
  period_ = s[0];
  for (int i = 0; i < period_; i++) unit_[i] = pick[s[1 + i]];
  // Always at least two whole repeats, so there is only one sensible answer.
  shown_ = period_ * 2 + x.rng.below(period_ * 2);
  phase_ = Ask;
  at_ = x.now;
}

void WhatComesNext::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  int seen = static_cast<int>(t / 130);
  for (int i = 0; i < shown_ && (phase_ != Ask || i <= seen); i++) x.c.set(i, dim(heartColor(unit_[i % period_]), 170));
  int answer = unit_[shown_ % period_];
  if (phase_ == Ask) {
    if (seen > shown_) x.c.set(shown_, dim(heartColor(White), pulse(x.now, 700, 0, 200)));
    int h = firstHeart(x.in.down());
    if (h < 0) return;
    at_ = x.now;
    if (h == answer) {
      score_++;
      x.snd.good();
      phase_ = Yes;
    } else {
      misses_++;
      x.snd.miss();
      phase_ = No;
    }
    return;
  }
  x.c.set(shown_, phase_ == Yes || blink(x.now, 300) ? heartColor(answer) : kOff);
  if (t < (phase_ == Yes ? 900u : 2200u)) return;
  if (misses_ >= 3) return finish(x, false, score_);
  if (score_ >= 20) return finish(x, true, score_);
  puzzle(x);
}

Hint WhatComesNext::want() const {
  Hint h;
  if (phase_ == Ask) h.mask = bit(unit_[shown_ % period_]);
  return h;
}

// ---------------------------------------------------------------- SecretCode

void SecretCode::reset(Ctx& x) {
  row_ = peg_ = 0;
  doneAt_ = 0;
  for (auto& c : code_) c = static_cast<uint8_t>(x.rng.below(kHearts));
}

void SecretCode::play(Ctx& x) {
  x.c.clear();
  // Clue stars count from red (1) through yellow (2) to green (3); dark means none.
  static constexpr Heart kCount[] = {Red, Red, Yellow, Green};
  int top = row_ > kRows - 1 ? row_ - (kRows - 1) : 0;
  for (int g = top; g <= row_ && g < kGuesses; g++) {
    int pegs = g < row_ ? kPegs : peg_;
    for (int i = 0; i < pegs; i++) x.c.set(g - top, i, dim(heartColor(guess_[g][i]), g < row_ ? 110 : 230));
    if (g == row_) {
      if (!doneAt_) x.c.set(g - top, peg_, dim(kSoftWhite, pulse(x.now, 900, 40, 255)));
      continue;
    }
    if (right_[g]) x.c.set(g - top, 3, dim(heartColor(kCount[right_[g]]), 200));  // right color, right place
    if (near_[g]) x.c.set(g - top, 4, dim(heartColor(kCount[near_[g]]), pulse(x.now, 1100, 30, 170)));  // wrong place
  }
  if (doneAt_) {
    if (x.now - doneAt_ < 2500) {
      bool won = right_[row_ - 1] == kPegs;
      for (int i = 0; i < kPegs; i++)
        x.c.set(row_ - 1 - (row_ > kRows ? row_ - kRows : 0), i, dim(heartColor(code_[i]), won || blink(x.now, 400) ? 255 : 30));
      return;
    }
    bool won = right_[row_ - 1] == kPegs;
    return finish(x, won, won ? kGuesses + 1 - row_ : 0);  // fewer guesses, more stars
  }
  int h = firstHeart(x.in.down());
  if (h < 0) return;
  x.snd.heart(h, 120);
  guess_[row_][peg_++] = static_cast<uint8_t>(h);
  if (peg_ < kPegs) return;
  int right = 0, inCode[kHearts] = {}, inGuess[kHearts] = {}, both = 0;
  for (int i = 0; i < kPegs; i++) {
    right += guess_[row_][i] == code_[i];
    inCode[code_[i]]++, inGuess[guess_[row_][i]]++;
  }
  for (int c = 0; c < kHearts; c++) both += inCode[c] < inGuess[c] ? inCode[c] : inGuess[c];
  right_[row_] = static_cast<uint8_t>(right);
  near_[row_] = static_cast<uint8_t>(both - right);
  row_++;
  peg_ = 0;
  if (right == kPegs) x.snd.good(), doneAt_ = x.now;
  else if (row_ >= kGuesses) x.snd.miss(), doneAt_ = x.now;
}

Hint SecretCode::want() const {
  Hint h;
  // Two wrong-ish guesses first, so the clues get drawn too.
  if (!doneAt_) h.mask = row_ < 2 ? bit((row_ + peg_) % kHearts) : bit(code_[peg_]);
  return h;
}

// ---------------------------------------------------------------- MemoryMatch

void MemoryMatch::reset(Ctx& x) {
  // Five colors, two pairs of each: ten different colors would be hard to tell apart through the
  // white windows. Any two stars of the same color match.
  for (int i = 0; i < kStars; i++) color_[i] = static_cast<uint8_t>(i % kHearts), found_[i] = false;
  for (int i = kStars - 1; i > 0; i--) {
    int j = x.rng.below(i + 1);
    uint8_t t = color_[i];
    color_[i] = color_[j], color_[j] = t;
  }
  col_ = first_ = second_ = -1;
  taps_ = turns_ = 0;
  left_ = kStars / 2;
}

void MemoryMatch::play(Ctx& x) {
  x.c.clear();
  for (int i = 0; i < kStars; i++) x.c.set(i, found_[i] ? dim(heartColor(color_[i]), 70) : dim(kSoftWhite, 45));
  if (first_ >= 0) x.c.set(first_, heartColor(color_[first_]));

  if (second_ >= 0) {
    bool same = color_[first_] == color_[second_];
    uint32_t t = x.now - showAt_;
    x.c.set(second_, heartColor(color_[second_]));
    if (same && blink(x.now, 200)) x.c.set(first_, kOff), x.c.set(second_, kOff);
    if (t < (same ? 700u : 1500u)) return;
    if (same) found_[first_] = found_[second_] = true, left_--;
    first_ = second_ = -1;
    if (!left_) finish(x, true, turns_, true);
    return;
  }

  int h = firstHeart(x.in.down());
  if (h >= 0) {
    if (h != col_) col_ = h, taps_ = 0;
    // Skip stars that are already found or turned over.
    for (int k = 0; k < kRows; k++) {
      taps_++;
      int s = star((taps_ - 1) % kRows, col_);
      if (!found_[s] && s != first_) break;
    }
    tapAt_ = x.now;
    x.snd.tone(1319, 35);
  }
  if (col_ < 0) return;
  int s = star((taps_ - 1) % kRows, col_);
  if (found_[s] || s == first_) {  // nothing left in this column
    col_ = -1;
    return;
  }
  x.c.set(s, dim(heartColor(White), pulse(x.now - tapAt_, 400, 120, 255)));
  if (x.now - tapAt_ < 750) return;
  col_ = -1;
  taps_ = 0;
  x.snd.heart(color_[s]);
  if (first_ < 0) {
    first_ = s;
    return;
  }
  second_ = s;
  showAt_ = x.now;
  turns_++;
  if (color_[first_] == color_[second_]) x.snd.good();
}

Hint MemoryMatch::want() const {
  Hint h;
  if (second_ >= 0 || col_ >= 0) return h;
  for (int s = 0; s < kStars; s++) {
    if (found_[s] || s == first_) continue;
    if (first_ >= 0 && color_[s] != color_[first_]) continue;
    h.mask = bit(s % kHearts);
    h.taps = 0;
    for (int r = 0; r <= s / kHearts; r++) {
      int o = star(r, s % kHearts);
      if (!found_[o] && o != first_) h.taps++;
    }
    return h;
  }
  return h;
}

// ---------------------------------------------------------------- FourInARow

const Color kFourSide[2] = {{255, 90, 0, 0}, {150, 0, 220, 0}};

void FourBoard::clear() {
  for (auto& c : cell) c = -1;
  line = 0;
}

int FourBoard::drop(int col, int who) {
  for (int r = kRows - 1; r >= 0; r--) {
    if (cell[star(r, col)] >= 0) continue;
    cell[star(r, col)] = static_cast<int8_t>(who);
    return star(r, col);
  }
  return -1;
}

bool FourBoard::wins(int who) {
  static constexpr int kDir[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
  for (int r = 0; r < kRows; r++)
    for (int c = 0; c < kHearts; c++)
      for (auto& d : kDir) {
        int n = 0;
        for (; n < 4; n++) {
          int rr = r + d[0] * n, cc = c + d[1] * n;
          if (rr >= kRows || cc < 0 || cc >= kHearts || cell[star(rr, cc)] != who) break;
          won[n] = star(rr, cc);
        }
        if (n == 4) {
          line = 1;
          return true;
        }
      }
  return false;
}

bool FourBoard::full() const {
  for (int c = 0; c < kHearts; c++)
    if (cell[c] < 0) return false;
  return true;
}

void FourBoard::draw(Ctx& x, int falling, uint32_t since) const {
  for (int i = 0; i < kStars; i++)
    if (cell[i] >= 0) x.c.set(i, dim(kFourSide[cell[i]], 150));
  if (falling >= 0) {
    int row = static_cast<int>((x.now - since) / 70);
    if (row < falling / kHearts) {
      x.c.set(falling, kOff);
      x.c.set(row, falling % kHearts, kFourSide[cell[falling]]);
    }
  }
  if (line)
    for (int s : won) x.c.set(s, blink(x.now, 260) ? heartColor(White) : kFourSide[cell[s]]);
}

void FourInARow::reset(Ctx& x) {
  b_.clear();
  turn_ = 0;
  last_ = -1;
  endAt_ = 0;
  at_ = x.now;
}

void FourInARow::play(Ctx& x) {
  x.c.clear();
  b_.draw(x, last_, at_);
  if (endAt_) {
    if (x.now - endAt_ > 2500) fin_.show(x, b_.line, b_.line ? kFourSide[turn_] : kSoftWhite);
    return;
  }
  // The top row glows in the color of whoever is next.
  for (int c = 0; c < kHearts; c++)
    if (b_.cell[c] < 0 && x.now - at_ > 300) x.c.set(0, c, dim(kFourSide[turn_], pulse(x.now, 1300, 8, 45)));
  int h = firstHeart(x.in.down());
  if (h < 0) return;
  int s = b_.drop(h, turn_);
  if (s < 0) return x.snd.tone(330, 80);
  last_ = s;
  at_ = x.now;
  x.snd.tone(turn_ ? 1175 : 1568, 90);
  if (b_.wins(turn_) || b_.full()) endAt_ = x.now;
  else turn_ = 1 - turn_;
}

Hint FourInARow::want() const {
  Hint h;
  if (endAt_) return h;
  for (int k = 0; k < kHearts; k++) {
    int c = (last_ + 1 + turn_ * 2 + k) % kHearts;
    if (b_.cell[c] < 0) return h.mask = bit(c), h;
  }
  return h;
}

// ---------------------------------------------------------------- WhatChanged

void WhatChanged::reset(Ctx& x) {
  score_ = misses_ = 0;
  picture(x);
}

void WhatChanged::picture(Ctx& x) {
  for (auto& p : pic_) p = -1;
  int n = 3 + score_;
  if (n > 14) n = 14;
  for (int placed = 0; placed < n;) {
    int s = x.rng.below(kStars);
    if (pic_[s] >= 0) continue;
    pic_[s] = static_cast<int8_t>(x.rng.below(kHearts));
    placed++;
  }
  do star_ = x.rng.below(kStars);
  while (pic_[star_] < 0);
  phase_ = Look;
  at_ = x.now;
}

void WhatChanged::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  auto draw = [&](int level) {
    for (int i = 0; i < kStars; i++)
      if (pic_[i] >= 0) x.c.set(i, dim(heartColor(pic_[i]), level));
  };
  switch (phase_) {
    case Look: {
      draw(190);
      uint32_t look = 2600 + score_ * 120u - x.set.speed % 3 * 400u;
      if (t < look) break;
      was_ = pic_[star_];
      pic_[star_] = static_cast<int8_t>((was_ + 1 + x.rng.below(kHearts - 1)) % kHearts);
      phase_ = Dark, at_ = x.now;
      break;
    }
    case Dark:
      if (t > 600) phase_ = Ask, at_ = x.now, x.snd.tone(1568, 60);
      break;
    case Ask: {
      draw(190);
      Mask d = x.in.down();
      if (!d) break;
      right_ = d & bit(star_ % kHearts);
      if (right_) score_++, x.snd.good();
      else misses_++, x.snd.miss();
      phase_ = Tell, at_ = x.now;
      break;
    }
    case Tell:
      draw(50);
      x.c.set(star_, heartColor(blink(x.now, 500) ? pic_[star_] : was_));
      if (t < (right_ ? 1300u : 2300u)) break;
      if (misses_ >= 3) return finish(x, false, score_);
      if (score_ >= 20) return finish(x, true, score_);
      picture(x);
      break;
  }
}

Hint WhatChanged::want() const {
  Hint h;
  if (phase_ == Ask) h.mask = bit(star_ % kHearts);
  return h;
}

}  // namespace rtp
