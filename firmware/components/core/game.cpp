#include "game.h"

#include <cstring>

namespace rtp {

void Settings::clean() {
  auto fix = [](uint8_t& v, uint8_t max, uint8_t def) {
    if (v > max) v = def;
  };
  fix(colors, 3, 2);
  fix(goal, 3, 1);
  fix(speed, 3, 1);
  fix(sound, 3, 2);
  fix(light, 3, 2);
  fix(clue, 2, 1);
  fix(coop, 2, 1);
}

uint32_t Settings::pack() const { return colors | goal << 2 | speed << 4 | clue << 6 | coop << 8; }

Settings Settings::unpack(uint32_t v) {
  Settings s;
  s.colors = v & 3;
  s.goal = v >> 2 & 3;
  s.speed = v >> 4 & 3;
  s.clue = v >> 6 & 3;
  s.coop = v >> 8 & 3;
  s.clean();
  return s;
}

void Keeper::begin() {
  if (!p_.load("scores", scores_, sizeof scores_)) memset(scores_, 0, sizeof scores_);
}

bool Keeper::submit(int game, int score, bool lowerIsBetter) {
  if (score <= 0 || game < 0 || game >= kMaxGames) return false;
  if (score > 255) score = 255;
  uint8_t& b = scores_[game];
  if (b && (lowerIsBetter ? score >= b : score <= b)) return false;
  b = static_cast<uint8_t>(score);
  p_.save("scores", scores_, sizeof scores_);
  return true;
}

void Finale::start(Ctx& x, bool won, int score, int best) {
  show(x, won, kGold);
  scored_ = true;
  score_ = score;
  best_ = best;
}

void Finale::show(Ctx& x, bool won, Color c) {
  active_ = true;
  scored_ = false;
  won_ = won;
  tint_ = c;
  at_ = x.now;
  if (won) x.snd.win();
  else x.snd.lose();
}

bool Finale::tick(Ctx& x) {
  if (!active_) return false;
  uint32_t t = x.now - at_;
  x.c.clear();
  if (t < kShowMs) {
    for (int i = 0; i < kStars; i++) {
      int row = i / kHearts, col = i % kHearts;
      if (won_) {
        // Rainbow rings from the middle.
        int d = (row > 1 ? row - 2 : 1 - row) + (col > 2 ? col - 2 : 2 - col);
        int k = static_cast<int>(t / 110) - d;
        if (k >= 0) x.c.set(i, dim(heartColor(k % kHearts), pulse(t + i * 40, 420, 90, 255)));
      } else {
        // The stars gently fall asleep, top row last.
        uint32_t off = 500 + (kRows - 1 - row) * 350u;
        if (t < off) x.c.set(i, dim(tint_, 90 - static_cast<int>(60 * t / off)));
      }
    }
    return false;
  }
  if (scored_) {
    // Past 20 the stars start over in pink, then purple.
    static constexpr Color kLayer[] = {kGold, kPink, kPurple};
    int s = score_ > 60 ? 60 : score_;
    int layer = s > 0 ? (s - 1) / kStars : 0;
    int top = s - layer * kStars;
    int shown = static_cast<int>((t - kShowMs) / 45);
    for (int i = 0; i < kStars; i++) {
      if (i < top && i <= shown) x.c.set(i, dim(kLayer[layer], 170));
      else if (layer > 0) x.c.set(i, dim(kLayer[layer - 1], 60));
    }
    if (best_ > 0 && best_ <= 60 && shown >= top) {
      int b = (best_ - 1) % kStars;
      x.c.set(b, dim(heartColor(White), pulse(x.now, 700, 30, 255)));
    }
  } else {
    x.c.fill(dim(tint_, pulse(x.now, 1600, 25, 120)));
  }
  if (x.in.chord()) {
    active_ = false;
    return true;
  }
  return false;
}

void SoloGame::tick(Ctx& x) {
  if (fin_.active()) {
    if (fin_.tick(x)) reset(x);
    ready_ = fin_.waiting(x.now);
    return;
  }
  play(x);
}

void SoloGame::finish(Ctx& x, bool won, int score, bool lowerIsBetter) {
  x.keep.submit(x.id, score, lowerIsBetter);
  fin_.start(x, won, score, x.keep.best(x.id));
}

void PartyGame::begin(Ctx& x) {
  shared_.reseed(x.party.seed());
  round_ = 0;
  asked_ = false;
  fin_.stop();
  reset(x);
}

void PartyGame::tick(Ctx& x) {
  PartyEvent e;
  // Wait for animations so nobody misses what happened, but not once the round is over.
  while ((fin_.active() || !busy(x)) && x.party.next(e)) {
    if (e.type == PartyEvent::kLeft) {
      onLeft(x, e.from);
    } else if (e.type == kAgain) {
      if (e.len < 1 || e.data[0] != static_cast<uint8_t>(round_)) continue;  // two players asked at once
      round_++;
      asked_ = false;
      fin_.stop();
      reset(x);
    } else if (!fin_.active()) {
      onMove(x, e);
    }
  }
  if (fin_.active()) {
    ready_ = fin_.waiting(x.now) && !asked_;
    if (fin_.tick(x)) {
      // Keep showing the score until the request comes back in order.
      if (!asked_) x.party.send1(kAgain, static_cast<uint8_t>(round_));
      asked_ = true;
      fin_.resume();
    }
    return;
  }
  play(x);
}

int nextColor(Rng& r, int colors, const uint8_t* soFar, int n) {
  int c = r.below(colors);
  if (n >= 3 && soFar[n - 1] == c && soFar[n - 2] == c && soFar[n - 3] == c) c = (c + 1 + r.below(colors - 1)) % colors;
  return c;
}

void packSteps(const uint8_t* steps, int n, uint8_t* out) {
  for (int i = 0; i < (n + 1) / 2; i++) out[i] = 0;
  for (int i = 0; i < n; i++) out[i / 2] |= static_cast<uint8_t>((steps[i] & 15) << (i % 2 * 4));
}
void unpackSteps(const uint8_t* in, int n, uint8_t* steps) {
  for (int i = 0; i < n; i++) steps[i] = in[i / 2] >> (i % 2 * 4) & 15;
}

void drawMiss(Ctx& x, uint32_t since) {
  uint32_t t = x.now - since;
  x.c.fill(dim(heartColor(Red), t < 400 ? 60 - static_cast<int>(t * 60 / 400) : 0));
}

}  // namespace rtp
