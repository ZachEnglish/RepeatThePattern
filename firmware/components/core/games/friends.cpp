#include "friends.h"

#include <cstring>

namespace rtp {

// A soft ripple that says "your friend is busy".
static void drawWaiting(Ctx& x, Color c) {
  for (int i = 0; i < kStars; i++) x.c.set(i, dim(c, pulse(x.now + (i / kHearts + i % kHearts) * 160, 2000, 6, 60)));
}

// ---------------------------------------------------------------- PatternTurn

void PatternTurn::start(Ctx& x, const uint8_t* steps, int n) {
  n_ = n > kMaxSteps ? kMaxSteps : n;
  memcpy(steps_, steps, static_cast<size_t>(n_));
  pos_ = 0;
  shown_ = -1;
  on_ = true;
  turn_ = false;
  at_ = x.now + 400;
}

PatternTurn::Result PatternTurn::tick(Ctx& x) {
  if (!on_) return Waiting;
  x.c.clear();
  if (!turn_) {
    if (static_cast<int32_t>(x.now - at_) < 0) return Waiting;
    uint32_t ms = x.set.stepMs(n_), t = x.now - at_;
    int i = static_cast<int>(t / ms);
    if (i >= n_) {
      turn_ = true;
      at_ = x.now;
      return n_ ? Waiting : Right;
    }
    if (i != shown_) shown_ = i, x.snd.heart(steps_[i], static_cast<uint16_t>(ms * 3 / 4));
    for (int k = 0; k < i; k++) x.c.set(k, dim(heartColor(steps_[k]), 45));
    if (t % ms < ms * 3 / 4) x.c.set(i, heartColor(steps_[i]));
    return Waiting;
  }
  for (int k = 0; k < pos_; k++) x.c.set(k, dim(heartColor(steps_[k]), 120));
  x.c.set(pos_, dim(kSoftWhite, pulse(x.now, 1200, 30, 200)));
  Mask d = x.in.down();
  for (int h = 0; h < kHearts; h++) {
    if (!(d & bit(h))) continue;
    if (steps_[pos_] != h) {
      on_ = false;
      return Wrong;
    }
    x.snd.heart(h);
    pos_++;
    at_ = x.now;
    if (pos_ >= n_) {
      on_ = false;
      return Right;
    }
  }
  return Waiting;
}

// ---------------------------------------------------------------- Together

uint32_t Together::digest() const {
  uint32_t d = static_cast<uint32_t>(len_ * 100000 + pos_ * 1000 + misses_ * 100 + seer_ * 10);
  for (int i = 0; i < len_; i++) d = d * 31 + steps_[i];
  return d;
}

int Together::owner(const Ctx& x, int step) const {
  if (mode_ == Seer) return 1 - seer_;
  if (mode_ == Half) return (step + seer_) % 2;
  // Band: deal the hearts out among whoever is still here.
  int n = countBits(x.party.alive()), k = steps_[step] % n;
  for (int i = 0; i < kMaxParty; i++)
    if (x.party.isAlive(i) && k-- == 0) return i;
  return 0;
}

bool Together::sees(const Ctx& x, int step) const {
  if (mode_ == Seer) return x.party.me() == seer_;
  if (mode_ == Half) return owner(x, step) == x.party.me();
  return true;
}

void Together::reset(Ctx& x) {
  colors_ = x.set.colorCount();
  int n = countBits(x.party.alive());
  if (mode_ == Band && colors_ < n) colors_ = n;  // everyone needs a heart
  seer_ = shared_.below(2);
  misses_ = pos_ = 0;
  mood_ = Calm;
  len_ = 0;
  for (; len_ < 2; len_++) steps_[len_] = static_cast<uint8_t>(nextColor(shared_, colors_, steps_, len_));
  round(x);
}

void Together::round(Ctx& x) {
  pos_ = 0;
  tag_++;
  phase_ = Intro;
  at_ = x.now;
  shown_ = -1;
  replays_ = 3;
  sent_ = 0;
}

bool Together::busy(Ctx& x) const { return mood_ != Calm && x.now - moodAt_ < (mood_ == Yay ? 1100u : 900u); }

void Together::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type != kPress || e.len < 2 || e.data[1] != tag_ || pos_ >= len_) return;
  int h = e.data[0];
  if (mode_ != Band && e.from != owner(x, pos_)) return;
  if (h == steps_[pos_] && e.from == owner(x, pos_)) {
    pos_++;
    x.snd.heart(h);
    if (pos_ < len_) return;
    if (len_ >= x.set.goalSteps()) return finish(x, true, len_);
    steps_[len_] = static_cast<uint8_t>(nextColor(shared_, colors_, steps_, len_));
    len_++;
    seer_ = 1 - seer_;
    mood_ = Yay;
  } else {
    if (++misses_ >= 3) return finish(x, false, len_ - 1);
    x.snd.miss();
    mood_ = Oops;
  }
  moodAt_ = x.now;
  round(x);
}

void Together::onLeft(Ctx& x, int) {
  if (!fin_.active()) round(x);  // the hearts are dealt again
}

void Together::play(Ctx& x) {
  x.c.clear();
  canPress_ = 0;
  if (mood_ != Calm) {
    uint32_t t = x.now - moodAt_;
    if (busy(x)) {
      if (mood_ == Oops) drawMiss(x, moodAt_);
      else
        for (int i = 0; i < kStars; i++)
          x.c.set(i, (i * 7 + t / 90) % 5 == 0 ? heartColor(i % kHearts) : dim(kGold, 40));
      at_ = x.now;
      return;
    }
    if (mood_ == Yay) x.snd.good();
    mood_ = Calm;
    at_ = x.now;
  }
  uint32_t t = x.now - at_, ms = x.set.stepMs(len_);
  int me = x.party.me();
  bool seer = mode_ == Seer && me == seer_, maker = mode_ == Seer && !seer;

  if (phase_ == Intro) {
    // Seer: an eye-shaped glow. Maker: the hearts light up.
    if (seer)
      for (int s : {6, 7, 8, 11, 12, 13}) x.c.set(s, dim(kPurple, 120));
    else if (maker) x.c.rowMask(3, static_cast<Mask>((1u << colors_) - 1), 90);
    else if (mode_ == Band) {
      for (int c = 0; c < colors_; c++) {  // my hearts
        int n = countBits(x.party.alive()), k = c % n, who = 0;
        for (int i = 0; i < kMaxParty; i++)
          if (x.party.isAlive(i) && k-- == 0) who = i;
        if (who == me) x.c.column(c, dim(heartColor(c), 120));
      }
    }
    if (t > 900) phase_ = maker ? Turn : Show, at_ = x.now, shown_ = -1;
    return;
  }
  if (phase_ == Show) {
    int i = static_cast<int>(t / ms);
    if (i >= len_) {
      phase_ = Turn;
      at_ = x.now;
    } else {
      bool see = sees(x, i);
      if (i != shown_) {
        shown_ = i;
        if (see) x.snd.heart(steps_[i], static_cast<uint16_t>(ms * 3 / 4));
      }
      for (int k = pos_; k < i; k++) x.c.set(k, sees(x, k) ? dim(heartColor(steps_[k]), 45) : dim(kSoftWhite, 60));
      for (int k = 0; k < pos_; k++) x.c.set(k, dim(heartColor(steps_[k]), 130));
      if (t % ms < ms * 3 / 4) x.c.set(i, see ? heartColor(steps_[i]) : kSoftWhite);
      return;
    }
  }
  // Turn: what is done is bright, what is left shows only as faint stars.
  bool staysLit = seer && x.set.coop == 0;
  for (int i = 0; i < len_; i++) {
    if (i < pos_) x.c.set(i, dim(heartColor(steps_[i]), 200));
    else x.c.set(i, staysLit ? dim(heartColor(steps_[i]), 70) : dim(kSoftWhite, 50));
  }
  if (pos_ >= len_) return;
  bool mine = mode_ == Band || owner(x, pos_) == me;
  if (seer) {
    if (staysLit) x.c.set(pos_, dim(heartColor(steps_[pos_]), pulse(x.now, 900, 60, 255)));
    if (x.set.coop == 1 && x.in.down() && replays_ > 0) {
      replays_--;
      phase_ = Show;
      at_ = x.now;
      shown_ = -1;
    }
    return;
  }
  if (mine) x.c.set(pos_, dim(heartColor(White), pulse(x.now, 900, 20, 150)));
  if (mine && owner(x, pos_) == me && x.now - sentAt_ > 150) canPress_ = bit(steps_[pos_]);
  Mask d = x.in.down();
  for (int h = 0; h < colors_; h++) {
    if (!(d & bit(h)) || !mine) continue;
    if (mode_ == Band) {  // someone else's heart does nothing here
      int n = countBits(x.party.alive()), k = h % n, who = -1;
      for (int i = 0; i < kMaxParty; i++)
        if (x.party.isAlive(i) && k-- == 0) who = i;
      if (who != me) continue;
    }
    uint8_t m[2] = {static_cast<uint8_t>(h), tag_};
    x.party.send(kPress, m, 2);
    sentAt_ = x.now;
    canPress_ = 0;
  }
}

Hint Together::want() const { return Hint{canPress_}; }

// ---------------------------------------------------------------- Race

void Race::reset(Ctx& x) {
  won_[0] = won_[1] = 0;
  len_ = 3;
  showAt_ = 0;
  round(x);
}

void Race::round(Ctx& x) {
  for (int i = 0; i < len_; i++) steps_[i] = static_cast<uint8_t>(nextColor(shared_, x.set.colorCount(), steps_, i));
  tag_++;
  done_ = false;
  againAt_ = 0;
  turn_.stop();
}

void Race::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type != kDone || e.len < 1 || e.data[0] != tag_ || e.from > 1) return;
  won_[e.from]++;
  last_ = e.from;
  bool mine = e.from == x.party.me();
  if (won_[e.from] >= 3) return finish(x, mine, won_[x.party.me()]);
  if (mine) x.snd.good();
  else x.snd.tone(784, 200);
  if (len_ < kMaxSteps) len_ += 2;
  if (len_ > kMaxSteps) len_ = kMaxSteps;
  showAt_ = x.now;
  round(x);
}

void Race::play(Ctx& x) {
  if (showAt_) {  // the score so far: my wins on the left, my friend's on the right
    x.c.clear();
    int me = x.party.me();
    for (int i = 0; i < won_[me]; i++) x.c.set(3 - i, 1, last_ == me && blink(x.now, 300) ? heartColor(White) : kGold);
    for (int i = 0; i < won_[1 - me]; i++) x.c.set(3 - i, 3, last_ != me && blink(x.now, 300) ? heartColor(White) : kPurple);
    if (x.now - showAt_ < 1600) return;
    showAt_ = 0;
  }
  if (done_) return drawWaiting(x, kGold);
  if (againAt_) {
    drawMiss(x, againAt_);
    if (x.now - againAt_ < 700) return;
    againAt_ = 0;
  }
  if (!turn_.on()) turn_.start(x, steps_, len_);
  switch (turn_.tick(x)) {
    case PatternTurn::Right:
      done_ = true;
      x.party.send1(kDone, tag_);
      break;
    case PatternTurn::Wrong:  // costs time: watch it again
      x.snd.miss();
      againAt_ = x.now;
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- StarToss

void StarToss::reset(Ctx& x) {
  rally_ = misses_ = 0;
  holder_ = shared_.below(2);
  dropAt_ = 0;
  launch(x);
}

void StarToss::launch(Ctx& x) {
  color_ = shared_.below(x.set.colorCount());
  tag_++;
  sent_ = landed_ = false;
  at_ = x.now;
}

void StarToss::onMove(Ctx& x, const PartyEvent& e) {
  if (e.from != holder_ || e.len < 1 || e.data[0] != tag_) return;
  if (e.type == kThrow) {
    rally_++;
    holder_ = 1 - holder_;
    x.snd.tone(static_cast<uint16_t>(1047 + (rally_ > 30 ? 30 : rally_) * 40), 90);
    if (rally_ >= 40) return finish(x, true, rally_);
    launch(x);
  } else if (e.type == kDrop) {
    misses_++;
    x.snd.miss();
    if (misses_ >= 3) return finish(x, false, rally_);
    dropAt_ = x.now;
    launch(x);
  }
}

void StarToss::play(Ctx& x) {
  x.c.clear();
  mine_ = x.party.me() == holder_;
  if (dropAt_) {
    drawMiss(x, dropAt_);
    for (int i = 0; i < 3 - misses_; i++) x.c.set(3, 1 + i, dim(kPink, 140));
    at_ = x.now;
    if (x.now - dropAt_ < 1100) return;
    dropAt_ = 0;
  }
  // First half of the flight is over the thrower's board, going up; the second half comes down here.
  uint32_t t = x.now - at_, half = flight() / 2;
  Color c = heartColor(color_);
  if (!mine_) {
    if (t < half) {
      int row = 3 - static_cast<int>(t * kRows / half);
      x.c.set(row, 2, c), x.c.set(row + 1, 2, dim(c, 60));
    } else {
      x.c.row(0, dim(kSoftWhite, pulse(x.now, 1500, 10, 60)));
    }
    return;
  }
  if (t < half) return;
  int row = static_cast<int>((t - half) * kRows / half);
  landed_ = row >= 2;
  uint32_t window = half + 350 + (rally_ > 24 ? 0 : (24 - rally_) * 25u);
  if (row > 3) {
    row = 3;
    c = dim(c, pulse(x.now, 200, 120, 255));
  }
  x.c.set(row, 2, c), x.c.set(row - 1, 2, dim(c, 50));
  if (row == 3) x.c.set(3, 1, dim(c, 60)), x.c.set(3, 3, dim(c, 60));
  if (sent_) return;
  Mask d = x.in.down();
  if (d && landed_) {
    sent_ = true;
    x.party.send1(d & bit(color_) ? kThrow : kDrop, tag_);
  } else if (t - half > half + window) {
    sent_ = true;
    x.party.send1(kDrop, tag_);
  }
}

Hint StarToss::want() const {
  Hint h;
  if (mine_ && landed_ && !sent_ && !dropAt_) h.mask = bit(color_);
  return h;
}

// ---------------------------------------------------------------- PatternDuel

void PatternDuel::reset(Ctx&) {
  maker_ = shared_.below(2);
  len_ = 3;
  turns_ = n_ = 0;
  lives_[0] = lives_[1] = 3;
  answering_ = sent_ = false;
  tellAt_ = sendAt_ = 0;
  turn_.stop();
}

void PatternDuel::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type == kPattern && !answering_ && e.from == maker_ && e.len >= 1 + (len_ + 1) / 2 && e.data[0] == len_) {
    unpackSteps(e.data + 1, len_, steps_);
    for (int i = 0; i < len_; i++) steps_[i] %= kHearts;
    answering_ = true;
    sent_ = false;
    if (x.party.me() != maker_) x.snd.good();
  } else if (e.type == kResult && answering_ && e.from == 1 - maker_ && e.len >= 1) {
    right_ = e.data[0];
    turns_++;
    if (!right_ && --lives_[e.from] <= 0) {
      return finish(x, e.from != x.party.me(), lives_[x.party.me()] * 5);
    }
    if (right_) x.snd.good();
    else x.snd.miss();
    maker_ = 1 - maker_;
    if (turns_ % 2 == 0 && ++len_ > kMaxSteps) return finish(x, true, kMaxSteps);  // nobody can go further
    answering_ = sent_ = false;
    n_ = 0;
    turn_.stop();
    tellAt_ = x.now;
  }
}

void PatternDuel::play(Ctx& x) {
  x.c.clear();
  int me = x.party.me();
  iMake_ = !answering_ && maker_ == me;
  if (tellAt_) {  // both players' lives
    for (int i = 0; i < lives_[me]; i++) x.c.set(3 - i, 1, kPink);
    for (int i = 0; i < lives_[1 - me]; i++) x.c.set(3 - i, 3, kPurple);
    x.c.row(0, dim(heartColor(right_ ? Green : Red), 60));
    if (x.now - tellAt_ < 1400) return;
    tellAt_ = 0;
  }
  if (iMake_) {
    for (int i = 0; i < len_; i++) x.c.set(i, i < n_ ? heartColor(mine_[i]) : dim(kSoftWhite, 70));
    if (n_ < len_) {
      x.c.set(n_, dim(kGold, pulse(x.now, 900, 40, 220)));
      int h = firstHeart(x.in.down());
      if (h >= 0) x.snd.heart(h), mine_[n_++] = static_cast<uint8_t>(h), sendAt_ = x.now;
    } else if (!sent_ && x.now - sendAt_ > 500) {
      uint8_t m[1 + kMaxSteps / 2] = {static_cast<uint8_t>(len_)};
      packSteps(mine_, len_, m + 1);
      x.party.send(kPattern, m, static_cast<uint8_t>(1 + (len_ + 1) / 2));
      sent_ = true;
    }
    return;
  }
  if (!answering_ || maker_ == me || sent_) return drawWaiting(x, maker_ == me ? kPink : kPurple);
  if (!turn_.on()) turn_.start(x, steps_, len_);
  PatternTurn::Result r = turn_.tick(x);
  if (r == PatternTurn::Waiting) return;
  sent_ = true;
  x.party.send1(kResult, r == PatternTurn::Right);
}

Hint PatternDuel::want() const {
  if (tellAt_ || sent_) return {};
  if (iMake_) return Hint{n_ < len_ ? bit((n_ + turns_) % kHearts) : Mask(0)};
  return turn_.hint();
}

// ---------------------------------------------------------------- StarMail

void StarMail::reset(Ctx&) {
  mine_ = Picture();
  n_ = 0;
  mails_ = 0;
  showing_ = false;
  flyAt_ = 0;
}

void StarMail::post(Ctx& x) {
  uint8_t m[13] = {};
  for (int i = 0; i < kStars; i++)
    for (int b = 0; b < kHearts; b++)
      if (mine_.cell[i] & bit(b)) m[(i * 5 + b) / 8] |= static_cast<uint8_t>(1u << ((i * 5 + b) % 8));
  x.party.send(kPicture, m, sizeof m);
  flyAt_ = x.now;
  static constexpr Note up[] = {{1047, 60}, {1319, 60}, {1568, 60}, {2093, 60}, {2637, 120}};
  x.snd.play(up);
}

void StarMail::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type != kPicture || e.len < 13) return;
  mails_++;
  if (e.from == x.party.me()) return;
  theirs_ = Picture();
  for (int i = 0; i < kStars; i++)
    for (int b = 0; b < kHearts; b++)
      if (e.data[(i * 5 + b) / 8] >> ((i * 5 + b) % 8) & 1) theirs_.cell[i] |= bit(b);
  showing_ = true;
  showAt_ = x.now;
  x.in.swallow();
  x.snd.signTune(x.party.player(e.from).sign.tune % kSignTunes);
}

void StarMail::play(Ctx& x) {
  x.c.clear();
  if (showing_) {  // it lands row by row
    int rows = static_cast<int>((x.now - showAt_) / 180);
    theirs_.draw(x.c);
    for (int i = 0; i < kStars; i++)
      if (i / kHearts > rows) x.c.set(i, kOff);
    if (rows > 6 && x.in.chord()) showing_ = false;
    return;
  }
  mine_.draw(x.c);
  if (flyAt_) {
    int up = static_cast<int>((x.now - flyAt_) / 160);
    x.c.clear();
    for (int i = 0; i < kStars; i++)
      if (i / kHearts - up >= 0) x.c.set(i / kHearts - up, i % kHearts, mixColor(mine_.cell[i]));
    if (up <= kRows) return;
    flyAt_ = 0;
    mine_ = Picture();
    n_ = 0;
    return;
  }
  Mask held = x.in.unionSoFar();
  x.c.set(n_, held ? mixColor(held) : dim(kSoftWhite, pulse(x.now, 1000, 40, 255)));
  Mask m = x.in.chord();
  if (!m) return;
  // Holding one heart sends the picture early.
  if (n_ && countBits(m) == 1 && x.in.chordMs() > 1200) return post(x);
  mine_.cell[n_++] = m;
  x.snd.chord(m, 140);
  if (n_ >= kStars) post(x);
}

Hint StarMail::want() const {
  if (showing_) return Hint{bit(Red)};
  if (flyAt_) return {};
  Hint h{bit(n_ % kHearts)};
  if (n_ == 7 && mails_ % 2) h.holdMs = 1300;
  return h;
}

// ---------------------------------------------------------------- LetterMail

void LetterMail::reset(Ctx&) {
  mine_.clear();
  inbox_.clear();
  mails_ = 0;
  flyAt_ = 0;
}

void LetterMail::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type != kWord || e.len < 1) return;
  Word w;
  w.n = e.data[0] > kMaxWord ? kMaxWord : e.data[0];
  if (!w.n || e.len < 1 + (w.n * 5 + 7) / 8) return;
  mails_++;
  if (e.from == x.party.me()) return;
  for (int i = 0; i < w.n; i++)
    for (int b = 0; b < kHearts; b++)
      if (e.data[1 + (i * 5 + b) / 8] >> ((i * 5 + b) % 8) & 1) w.letter[i] |= bit(b);
  x.in.swallow();
  x.snd.signTune(x.party.player(e.from).sign.tune % kSignTunes);
  inbox_.read(x, w);
}

void LetterMail::play(Ctx& x) {
  if (inbox_.reading()) {
    inbox_.tick(x);
    return;
  }
  if (flyAt_) {
    x.c.clear();
    int up = 3 - static_cast<int>((x.now - flyAt_) / 160);
    x.c.set(up, 2, kPink), x.c.set(up + 1, 1, dim(kPink, 90)), x.c.set(up + 1, 3, dim(kPink, 90));
    if (up < -1) flyAt_ = 0;
    return;
  }
  if (!mine_.tick(x)) return;
  const Word& w = mine_.word();
  uint8_t m[1 + kMaxWord * 5 / 8] = {w.n};
  for (int i = 0; i < w.n; i++)
    for (int b = 0; b < kHearts; b++)
      if (w.letter[i] & bit(b)) m[1 + (i * 5 + b) / 8] |= static_cast<uint8_t>(1u << ((i * 5 + b) % 8));
  x.party.send(kWord, m, static_cast<uint8_t>(1 + (w.n * 5 + 7) / 8));
  x.snd.good();
  mine_.clear();
  flyAt_ = x.now;
}

Hint LetterMail::want() const {
  if (inbox_.reading()) return Hint{bit(Red)};
  if (flyAt_) return {};
  static constexpr char kSay[] = "HI";
  return Hint{mine_.word().n < 2 ? kLetterCode[kSay[mine_.word().n] - 'A'] : kLetterDone};
}

// ---------------------------------------------------------------- FourLink

uint32_t FourLink::digest() const {
  uint32_t d = static_cast<uint32_t>(turn_);
  for (int8_t c : b_.cell) d = d * 31 + static_cast<uint32_t>(c + 1);
  return d;
}

void FourLink::reset(Ctx& x) {
  b_.clear();
  turn_ = shared_.below(2);
  last_ = sentFor_ = winner_ = -1;
  moves_ = 0;
  at_ = x.now;
}

void FourLink::onMove(Ctx& x, const PartyEvent& e) {
  if (e.type != kPut || e.from != turn_ || e.len < 2 || e.data[0] >= kHearts || e.data[1] != moves_) return;
  int s = b_.drop(e.data[0], turn_);
  if (s < 0) return;
  last_ = s;
  at_ = x.now;
  moves_++;
  x.snd.tone(turn_ ? 1175 : 1568, 90);
  if (b_.wins(turn_)) return finish(x, turn_ == x.party.me(), 20 - moves_);
  if (b_.full()) return finish(x, true, 0);
  turn_ = 1 - turn_;
}

void FourLink::play(Ctx& x) {
  x.c.clear();
  b_.draw(x, last_, at_);
  mine_ = turn_ == x.party.me() && sentFor_ != moves_;
  if (turn_ != x.party.me()) return;
  for (int c = 0; c < kHearts; c++)
    if (b_.cell[c] < 0 && x.now - at_ > 300) x.c.set(0, c, dim(kFourSide[turn_], pulse(x.now, 1300, 8, 60)));
  int h = firstHeart(x.in.down());
  if (h < 0 || !mine_) return;
  if (b_.cell[h] >= 0) return x.snd.tone(330, 80);
  uint8_t m[2] = {static_cast<uint8_t>(h), static_cast<uint8_t>(moves_)};
  x.party.send(kPut, m, 2);
  sentFor_ = moves_;
}

Hint FourLink::want() const {
  if (!mine_) return {};
  for (int k = 0; k < kHearts; k++) {
    int c = (last_ + 1 + turn_ * 2 + k) % kHearts;
    if (b_.cell[c] < 0) return Hint{bit(c)};
  }
  return {};
}

// ---------------------------------------------------------------- PassItAlong

void PassItAlong::reset(Ctx& x) {
  len_ = misses_ = 0;
  turn_ = x.party.nextAlive(shared_.below(x.party.count()));
  oops_ = false;
  hop(x);
}

void PassItAlong::hop(Ctx& x) {
  tag_++;
  phase_ = Hop;
  ans_.stop();
  hopAt_ = x.now;
}

void PassItAlong::onMove(Ctx& x, const PartyEvent& e) {
  if (e.from != turn_ || e.len < 2 || e.data[1] != tag_) return;
  if (e.type == kAdd) {
    steps_[len_++] = e.data[0] % kHearts;
    x.snd.good();
    oops_ = false;
    if (len_ >= x.set.goalSteps()) return finish(x, true, len_);
  } else if (e.type == kMiss) {
    x.snd.miss();
    oops_ = true;
    if (++misses_ >= 3) return finish(x, false, len_);
  } else {
    return;
  }
  turn_ = x.party.nextAlive(turn_);
  hop(x);
}

void PassItAlong::onLeft(Ctx& x, int who) {
  if (who != turn_ || fin_.active()) return;
  turn_ = x.party.nextAlive(turn_);
  hop(x);
}

void PassItAlong::play(Ctx& x) {
  x.c.clear();
  mine_ = x.party.me() == turn_;
  auto say = [&](uint8_t type, int color) {
    uint8_t m[2] = {static_cast<uint8_t>(color), tag_};
    x.party.send(type, m, 2);
    phase_ = Sent;
  };
  switch (phase_) {
    case Hop: {
      uint32_t t = x.now - hopAt_;
      if (oops_ && t < 450) return drawMiss(x, hopAt_);
      if (mine_) x.c.fill(dim(kGold, t < 700 ? static_cast<int>(t * 110 / 700) : 0));
      if (t < 700) return;
      phase_ = !mine_ ? Sent : len_ ? Answer : Add;
      at_ = x.now;
      if (phase_ == Answer) ans_.start(x, steps_, len_);
      break;
    }
    case Answer: {
      PatternTurn::Result r = ans_.tick(x);
      if (r == PatternTurn::Right) phase_ = Add, at_ = x.now;
      else if (r == PatternTurn::Wrong || (ans_.answering() && ans_.quietMs(x.now) > 25000)) say(kMiss, 0);
      break;
    }
    case Add: {
      for (int i = 0; i < len_; i++) x.c.set(i, dim(heartColor(steps_[i]), 90));
      x.c.set(len_, dim(kGold, pulse(x.now, 500, 40, 255)));
      int h = firstHeart(x.in.down());
      if (h >= 0) x.snd.heart(h), say(kAdd, h);
      else if (x.now - at_ > 25000) say(kMiss, 0);
      break;
    }
    case Sent:
      // Whose turn it is, in their own star sign, with how far the pattern has come.
      drawWaiting(x, mixColor(x.party.player(turn_).sign.color));
      for (int i = 0; i < len_; i++) x.c.set(i, dim(kSoftWhite, 110));
      break;
  }
}

Hint PassItAlong::want() const {
  if (!mine_) return {};
  if (phase_ == Answer) return ans_.hint();
  if (phase_ == Add) return Hint{bit((len_ * 2 + turn_) % kHearts)};
  return {};
}

// ---------------------------------------------------------------- HotStar

uint32_t HotStar::digest() const {
  uint32_t d = static_cast<uint32_t>(holder_ * 10 + color_);
  for (int l : lives_) d = d * 5 + static_cast<uint32_t>(l);
  return d * 1000 + static_cast<uint32_t>(passes_);
}

int HotStar::nextIn(const Ctx& x, int from) const {
  int n = x.party.count();
  for (int k = 1; k <= n; k++)
    if (in(x, (from + k) % n)) return (from + k) % n;
  return from;
}

void HotStar::reset(Ctx& x) {
  for (int i = 0; i < kMaxParty; i++) lives_[i] = i < x.party.count() && x.party.isAlive(i) ? 3 : 0;
  holder_ = nextIn(x, shared_.below(x.party.count()));
  color_ = shared_.below(x.set.colorCount());
  passes_ = 0;
  tag_++;
  music_++;
  burned_ = sentTag_ = -1;
  burnAt_ = 0;
  startAt_ = tickAt_ = gotAt_ = x.now;
  stopAfter_ = 7000 + static_cast<uint32_t>(x.rng.below(11000));
  stopSent_ = false;
}

bool HotStar::settle(Ctx& x) {
  int left = 0, who = 0;
  for (int i = 0; i < x.party.count(); i++)
    if (in(x, i)) left++, who = i;
  if (left > 1) return false;
  finish(x, who == x.party.me(), lives_[x.party.me()] * 5);
  return true;
}

void HotStar::onMove(Ctx& x, const PartyEvent& e) {
  if (e.len < 1) return;
  if (e.type == kPass && e.from == holder_ && e.data[0] == tag_) {
    passes_++;
    holder_ = nextIn(x, holder_);
    color_ = shared_.below(x.set.colorCount());
    tag_++;
    gotAt_ = x.now;
    if (holder_ == x.party.me()) x.snd.tone(2093, 80);
  } else if (e.type == kStop && e.data[0] == music_) {
    burned_ = holder_;
    lives_[holder_]--;
    music_++;
    tag_++;
    x.snd.miss();
    if (settle(x)) return;
    if (!in(x, holder_)) holder_ = nextIn(x, holder_);
    color_ = shared_.below(x.set.colorCount());
    burnAt_ = x.now;
    stopAfter_ = 6000 + static_cast<uint32_t>(x.rng.below(10000));
    stopSent_ = false;
  }
}

void HotStar::onLeft(Ctx& x, int who) {
  lives_[who] = 0;
  if (fin_.active() || settle(x)) return;
  if (who == holder_) {
    holder_ = nextIn(x, holder_);
    tag_++;
    gotAt_ = x.now;
  }
}

void HotStar::play(Ctx& x) {
  x.c.clear();
  int me = x.party.me();
  mine_ = false;
  if (burnAt_) {
    for (int i = 0; i < x.party.count(); i++) {  // everyone's lives, one column each
      Color c = mixColor(x.party.player(i).sign.color);
      for (int k = 0; k < lives_[i]; k++) x.c.set(3 - k, i, dim(c, 150));
      if (i == burned_) x.c.set(3 - lives_[i], i, blink(x.now, 250) ? heartColor(Red) : kOff);
    }
    if (x.now - burnAt_ < 1800) return;
    burnAt_ = 0;
    startAt_ = tickAt_ = gotAt_ = x.now;
  }
  uint32_t t = x.now - startAt_;
  // Only the leader decides when the music stops, so it stops once for everyone.
  if (x.party.leading() && t > stopAfter_ && !stopSent_) {
    stopSent_ = true;
    x.party.send1(kStop, music_);
  }
  uint32_t beat = t > 14000 ? 130 : 340 - t * 210 / 14000;
  if (x.now - tickAt_ >= beat) {
    tickAt_ = x.now;
    high_ = !high_;
    if (!x.snd.busy()) x.snd.tone(high_ ? 1319 : 1047, 40);
  }
  if (holder_ != me) {
    if (!in(x, me)) return x.c.set(3, 2, dim(kSoftWhite, pulse(x.now, 2500, 10, 80)));
    drawWaiting(x, mixColor(x.party.player(holder_).sign.color));
    return;
  }
  Color c = heartColor(color_);
  for (int s : {2, 6, 7, 8, 12}) x.c.set(s, dim(c, high_ ? 255 : 130));
  if (sentTag_ == tag_) return;
  bool locked = lockAt_ && x.now - lockAt_ < 600;
  mine_ = !locked && x.now - gotAt_ > 250;
  Mask d = x.in.down();
  if (!d || locked) return;
  if (d & bit(color_)) {
    sentTag_ = tag_;
    x.party.send1(kPass, tag_);
  } else {
    lockAt_ = x.now;
    x.snd.tone(330, 120);
  }
}

Hint HotStar::want() const { return Hint{mine_ ? bit(color_) : Mask(0)}; }

// ---------------------------------------------------------------- LastStar

void LastStar::reset(Ctx& x) {
  in_ = x.party.alive();
  len_ = 3;
  tellAt_ = 0;
  round(x);
}

void LastStar::round(Ctx& x) {
  for (int i = 0; i < len_; i++) steps_[i] = static_cast<uint8_t>(nextColor(shared_, x.set.colorCount(), steps_, i));
  done_ = missed_ = 0;
  tag_++;
  turn_.stop();
  started_ = false;
}

void LastStar::settle(Ctx& x) {
  if ((done_ | missed_) != in_) return;
  int me = x.party.me();
  if (done_) in_ = done_;  // if everyone slipped, everyone gets another go
  if (countBits(in_) <= 1 || len_ >= kMaxSteps) return finish(x, in_ >> me & 1, len_);
  if (missed_ >> me & 1 && !(in_ >> me & 1)) x.snd.lose();
  else x.snd.good();
  if (done_) len_++;
  tellAt_ = x.now;
  round(x);
}

void LastStar::onMove(Ctx& x, const PartyEvent& e) {
  Mask who = static_cast<Mask>(1u << e.from);
  if (e.len < 1 || e.data[0] != tag_ || !(in_ & who) || ((done_ | missed_) & who)) return;
  if (e.type == kDone) done_ |= who;
  else if (e.type == kMiss) missed_ |= who;
  settle(x);
}

void LastStar::onLeft(Ctx& x, int who) {
  Mask keep = static_cast<Mask>(~(1u << who));
  in_ &= keep, done_ &= keep, missed_ &= keep;
  if (fin_.active()) return;
  if (countBits(in_) <= 1) return finish(x, in_ >> x.party.me() & 1, len_);
  settle(x);
}

void LastStar::play(Ctx& x) {
  x.c.clear();
  int me = x.party.me();
  auto others = [&](int level) {  // who is still shining
    for (int i = 0; i < x.party.count(); i++)
      if (in_ >> i & 1) x.c.set(3, i, dim(mixColor(x.party.player(i).sign.color), done_ >> i & 1 ? 255 : level));
  };
  if (tellAt_) {
    others(200);
    for (int c = 0; c < kHearts && in_ >> me & 1; c++) x.c.set(1, c, dim(kGold, 150));
    if (x.now - tellAt_ < 1300) return;
    tellAt_ = 0;
  }
  if (!(in_ >> me & 1) || (started_ && !turn_.on())) return others(pulse(x.now, 1500, 20, 120));
  if (!started_) started_ = true, turn_.start(x, steps_, len_);
  PatternTurn::Result r = turn_.tick(x);
  bool slow = turn_.answering() && turn_.quietMs(x.now) > 10000;
  if (r == PatternTurn::Right) {
    x.party.send1(kDone, tag_);
  } else if (r == PatternTurn::Wrong || slow) {
    x.snd.miss();
    turn_.stop();
    x.party.send1(kMiss, tag_);
  }
}

}  // namespace rtp
