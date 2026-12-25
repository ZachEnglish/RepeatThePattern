#include "repeat.h"

namespace rtp {

void drawStep(Ctx& x, int index, Mask m, int level, bool rows) {
  if (rows) {  // one row is one step; four rows to a page
    x.c.rowMask(index % kRows, m, level);
    return;
  }
  int h = firstHeart(m);
  if (h < 0) return;
  Color c = dim(heartColor(h), level);
  switch (x.set.clue) {
    case 0: x.c.column(h, c); break;       // directly above its own heart
    case 2: x.c.set(1, 2, c); break;       // always the same star
    default: x.c.set(index % kStars, c);  // fills the sky in order
  }
}

// ---------------------------------------------------------------- Repeat

void Repeat::reset(Ctx& x) {
  len_ = misses_ = 0;
  goal_ = x.set.goalSteps();
  colors_ = x.set.colorCount();
  taps_.reset();
  grow(x);
  go(x, Rest);
}

void Repeat::grow(Ctx& x) {
  Step s;
  uint8_t hearts[kMaxSteps];
  for (int i = 0; i < len_; i++) hearts[i] = static_cast<uint8_t>(firstHeart(steps_[i].mask));
  int c = nextColor(x.rng, colors_, hearts, len_);
  if (r_.kinds) {
    // Two taps on the same heart in a row would look like a double tap.
    if (len_ && c == hearts[len_ - 1]) c = (c + 1 + x.rng.below(colors_ - 1)) % colors_;
    int k = x.rng.below(100);
    s.kind = k < 50 ? TapReader::Tap : k < 75 ? TapReader::Double : TapReader::Hold;
  }
  s.mask = bit(c);
  // Ease in with single hearts, then about two chords in every five steps.
  if (r_.chords && len_ > 0 && (len_ == 1 || x.rng.chance(40)))
    s.mask |= bit((c + 1 + x.rng.below(colors_ - 1)) % colors_);
  steps_[len_++] = s;
}

uint32_t Repeat::length(const Ctx& x, int i) const {
  uint32_t ms = x.set.stepMs(len_);
  if (steps_[i].kind == TapReader::Hold) return ms + 450;
  if (steps_[i].kind == TapReader::Double) return ms + 150;
  return ms;
}

void Repeat::sing(Ctx& x, const Step& s, uint32_t ms) {
  int h = firstHeart(s.mask);
  if (countBits(s.mask) > 1) {
    x.snd.chord(s.mask, static_cast<uint16_t>(ms));
  } else if (s.kind == TapReader::Double) {
    uint16_t third = static_cast<uint16_t>(ms / 3);
    Note n[] = {{heartHz(h), third}, {0, third}, {heartHz(h), third}};
    x.snd.play(n);
  } else {
    x.snd.heart(h, static_cast<uint16_t>(ms));
  }
}

void Repeat::drawFound(Ctx& x) {
  bool rows = r_.chords;
  int page = rows ? (pos_ ? (pos_ - 1) / kRows : 0) : 0;
  if (x.set.clue == 1 || rows)
    for (int i = page * (rows ? kRows : 0); i < pos_; i++) {
      int s = r_.backwards ? len_ - 1 - i : i;
      drawStep(x, rows ? i : s, steps_[s].mask, 110, rows);
    }
}

void Repeat::answer(Ctx& x, Mask m, uint8_t kind) {
  const Step& s = steps_[expected()];
  if (m == s.mask && kind == s.kind) {
    pos_++;
    if (pos_ < len_) return;
    if (len_ >= goal_ || len_ >= kMaxSteps) return finish(x, true, len_);
    go(x, Good);
    return;
  }
  misses_++;
  x.snd.miss();
  if (misses_ >= 3) return finish(x, false, len_ - 1);
  go(x, Bad);
}

void Repeat::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  switch (phase_) {
    case Rest:
      if (t > 500) go(x, Show), stepAt_ = x.now;
      break;

    case Show: {
      if (shown_ < 0) shown_ = 0, sing(x, steps_[0], length(x, 0) * 3 / 4);
      uint32_t full = length(x, shown_), on = x.now - stepAt_;
      if (on >= full) {
        shown_++;
        stepAt_ += full;
        if (shown_ >= len_) {
          pos_ = 0;
          pressed_ = 0;
          taps_.reset();
          go(x, Turn);
          break;
        }
        sing(x, steps_[shown_], length(x, shown_) * 3 / 4);
        full = length(x, shown_);
        on = 0;
      }
      if (r_.ears) {
        x.c.set(shown_, on < full * 3 / 4 ? kSoftWhite : dim(kSoftWhite, 60));
        break;
      }
      // Earlier steps stay faintly lit, so the shape of the pattern builds up.
      if (r_.chords || x.set.clue == 1)
        for (int i = r_.chords ? shown_ / kRows * kRows : 0; i < shown_; i++)
          drawStep(x, i, steps_[i].mask, 45, r_.chords);
      uint32_t lit = full * 3 / 4;
      bool light = on < lit;
      if (steps_[shown_].kind == TapReader::Double) light = on < lit / 3 || (on >= lit * 2 / 3 && on < lit);
      if (light) drawStep(x, shown_, steps_[shown_].mask, 255, r_.chords);
      break;
    }

    case Turn: {
      drawFound(x);
      // The next star to win back breathes softly.
      if (!r_.chords && x.set.clue == 1) x.c.set(expected(), dim(kSoftWhite, pulse(x.now, 1200, 30, 160)));
      Mask play = static_cast<Mask>((1u << colors_) - 1);
      Mask d = x.in.down() & play;
      if (d) {
        pressed_ = d, pressAt_ = x.now;
        x.snd.heart(firstHeart(d), 200);
      }
      Mask glow = (x.in.held() & play) | (x.now - pressAt_ < 160 ? pressed_ : 0);
      if (glow) {
        if (r_.chords) x.c.rowMask(pos_ % kRows, glow);
        else if (r_.ears || x.set.clue != 1) drawStep(x, expected(), bit(firstHeart(glow)), 255, false);
        else x.c.set(expected(), heartColor(firstHeart(glow)));
      }
      if (r_.chords) {
        Mask m = x.in.chord() & play;
        if (m) answer(x, m, TapReader::Tap);
      } else if (r_.kinds) {
        taps_.update(x.now, x.in);
        TapReader::Result r;
        while (phase_ == Turn && !fin_.active() && taps_.next(r))
          if (play & bit(r.heart)) answer(x, bit(r.heart), r.kind);
      } else {
        for (int h = 0; h < kHearts && phase_ == Turn && !fin_.active(); h++)
          if (d & bit(h)) answer(x, bit(h), TapReader::Tap);
      }
      break;
    }

    case Good:
      pos_ = len_;
      drawFound(x);
      if (x.now - pressAt_ < 160 && !r_.chords) drawStep(x, expected() < 0 ? 0 : len_ - 1, pressed_, 255, false);
      if (shown_ < 0 && t > 220) shown_ = 0, x.snd.good();
      if (t > 850) grow(x), go(x, Rest);
      break;

    case Bad:
      drawMiss(x, at_);
      // Lives left, as hearts on the bottom row.
      for (int i = 0; i < 3 - misses_; i++) x.c.set(3, 1 + i, dim(kPink, 140));
      if (t > 1100) go(x, Rest);
      break;
  }
}

Hint Repeat::want() const {
  Hint h;
  if (phase_ != Turn || pos_ >= len_ || (r_.kinds && !taps_.idle())) return h;
  const Step& s = steps_[expected()];
  h.mask = s.mask;
  if (s.kind == TapReader::Double) h.taps = 2;
  if (s.kind == TapReader::Hold) h.holdMs = TapReader::kHoldMs + 100;
  return h;
}

// ---------------------------------------------------------------- PassItOn

static constexpr Color kSide[2] = {kPink, {0, 90, 255, 70}};

void PassItOn::reset(Ctx& x) {
  len_ = pos_ = turn_ = 0;
  passing_ = true;
  at_ = x.now;
}

void PassItOn::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  if (passing_) {  // the whole sky turns the next player's color
    x.c.fill(dim(kSide[turn_], t < 900 ? 130 - static_cast<int>(t * 120 / 900) : 0));
    if (t > 900) passing_ = false, pos_ = 0;
    return;
  }
  for (int i = 0; i < pos_; i++) x.c.set(i, dim(heartColor(steps_[i]), 120));
  // Gold star: time to add your own.
  x.c.set(pos_, dim(pos_ == len_ ? kGold : kSide[turn_], pulse(x.now, pos_ == len_ ? 500 : 1200, 30, 200)));
  int h = firstHeart(x.in.down());
  if (h < 0 || h >= x.set.colorCount()) return;
  x.snd.heart(h);
  if (pos_ < len_) {
    if (steps_[pos_] != h) {
      // The other player wins, in their color.
      fin_.show(x, true, kSide[1 - turn_]);
      return;
    }
    pos_++;
    return;
  }
  steps_[len_++] = static_cast<uint8_t>(h);
  if (len_ >= kMaxSteps) return finish(x, true, kMaxSteps);  // they filled the sky together
  turn_ = 1 - turn_;
  passing_ = true;
  at_ = x.now;
}

Hint PassItOn::want() const {
  Hint h;
  if (!passing_) h.mask = pos_ < len_ ? bit(steps_[pos_]) : bit(len_ % 2);
  return h;
}

// ---------------------------------------------------------------- SillyUnicorn

void SillyUnicorn::reset(Ctx& x) {
  len_ = 3;
  n_ = score_ = misses_ = 0;
  go(x, Make);
}

void SillyUnicorn::play(Ctx& x) {
  x.c.clear();
  uint32_t t = x.now - at_;
  int colors = x.set.colorCount();
  switch (phase_) {
    case Make: {
      for (int i = 0; i < len_; i++) x.c.set(i, i < n_ ? heartColor(made_[i]) : dim(kSoftWhite, 70));
      if (n_ < len_) x.c.set(n_, dim(kSoftWhite, pulse(x.now, 900, 60, 255)));
      int h = firstHeart(x.in.down());
      if (n_ < len_ && h >= 0 && h < colors) {
        x.snd.heart(h);
        made_[n_++] = static_cast<uint8_t>(h);
        at_ = x.now;
      } else if (n_ == len_ && t > 700) {
        for (int i = 0; i < len_; i++) copy_[i] = made_[i];
        wrongAt_ = -1;
        if (x.rng.chance(50)) {
          wrongAt_ = x.rng.below(len_);
          copy_[wrongAt_] = static_cast<uint8_t>((made_[wrongAt_] + 1 + x.rng.below(colors - 1)) % colors);
        }
        go(x, Copy);
      }
      break;
    }
    case Copy: {
      uint32_t ms = x.set.stepMs(len_);
      int i = static_cast<int>(t / ms);
      if (i >= len_) {
        go(x, Judge);
        break;
      }
      if (i != shown_) shown_ = i, x.snd.heart(copy_[i], static_cast<uint16_t>(ms * 3 / 4));
      if (t % ms < ms * 3 / 4) x.c.set(i, heartColor(copy_[i]));
      break;
    }
    case Judge: {
      // Green tick column = the unicorn got it right. Red column = it was being silly.
      x.c.column(Red, dim(heartColor(Red), pulse(x.now, 900, 20, 200)));
      x.c.column(Green, dim(heartColor(Green), pulse(x.now + 450, 900, 20, 200)));
      Mask d = x.in.down() & (bit(Red) | bit(Green));
      if (!d) break;
      bool saysRight = d & bit(Green);
      right_ = saysRight == (wrongAt_ < 0);
      if (right_) score_++, x.snd.good();
      else misses_++, x.snd.miss();
      go(x, Tell);
      break;
    }
    case Tell:
      // Shows what was made, with the silly star blinking between the two colors.
      for (int i = 0; i < len_; i++) x.c.set(i, dim(heartColor(made_[i]), 120));
      if (wrongAt_ >= 0) x.c.set(wrongAt_, heartColor(blink(x.now, 500) ? copy_[wrongAt_] : made_[wrongAt_]));
      x.c.row(3, right_ ? dim(heartColor(Green), 90) : dim(heartColor(Red), 60));
      if (t < 2000) break;
      if (misses_ >= 3) return finish(x, false, score_);
      if (right_ && len_ < x.set.goalSteps() && len_ < 15) len_++;
      else if (right_ && score_ >= 20) return finish(x, true, score_);
      n_ = 0;
      go(x, Make);
      break;
  }
}

Hint SillyUnicorn::want() const {
  Hint h;
  if (phase_ == Make && n_ < len_) h.mask = bit(n_ % 2);
  if (phase_ == Judge) h.mask = wrongAt_ < 0 ? bit(Green) : bit(Red);
  return h;
}

}  // namespace rtp
