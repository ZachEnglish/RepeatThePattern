// Games for two to five devices. See party.h for how moves travel, and PartyGame for the rule
// that shared state only changes in onMove() and onLeft().
#pragma once
#include "../game.h"
#include "create.h"
#include "repeat.h"
#include "think.h"

namespace rtp {

// Shows a pattern on this device and takes the player's answer.
class PatternTurn {
 public:
  enum Result { Waiting, Right, Wrong };
  void start(Ctx& x, const uint8_t* steps, int n);
  void stop() { on_ = false; }
  Result tick(Ctx& x);
  bool on() const { return on_; }
  bool answering() const { return on_ && turn_; }
  int position() const { return pos_; }
  uint32_t quietMs(uint32_t now) const { return now - at_; }  // since the last correct press
  Hint hint() const {
    Hint h;
    if (answering() && pos_ < n_) h.mask = bit(steps_[pos_]);
    return h;
  }

 private:
  uint8_t steps_[kMaxSteps] = {};
  int n_ = 0, pos_ = 0, shown_ = -1;
  bool on_ = false, turn_ = false;
  uint32_t at_ = 0;
};

// Two or more players press one shared pattern.
//   Seer: one sees it and calls it out, the other presses. They swap every round.
//   Half: each player sees every other step.
//   Band: everyone sees it, but each heart belongs to one player.
class Together : public PartyGame {
 public:
  enum Mode { Seer, Half, Band };
  explicit Together(Mode m) : mode_(m) {}
  uint32_t digest() const override;

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  void onLeft(Ctx& x, int who) override;
  bool busy(Ctx& x) const override;
  Hint want() const override;

 private:
  enum : uint8_t { kPress = 1 };
  int owner(const Ctx& x, int step) const;  // who must press this step
  bool sees(const Ctx& x, int step) const;
  void round(Ctx& x);
  Mode mode_;
  uint8_t steps_[kMaxSteps] = {};
  int len_ = 0, pos_ = 0, misses_ = 0, seer_ = 0, colors_ = 4;
  uint8_t tag_ = 0;  // changes whenever the pattern starts over, so late presses are ignored
  // local
  enum { Intro, Show, Turn } phase_ = Intro;
  enum { Calm, Yay, Oops } mood_ = Calm;
  uint32_t at_ = 0, moodAt_ = 0, sentAt_ = 0;
  int shown_ = -1, replays_ = 0, sent_ = 0;
  Mask canPress_ = 0;
};

// The same pattern on both devices. First to finish takes the round; three rounds win.
class Race : public PartyGame {
 public:
  uint32_t digest() const override { return len_ * 100 + won_[0] * 10 + won_[1]; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  bool busy(Ctx& x) const override { return showAt_ && x.now - showAt_ < 1600; }
  Hint want() const override { return showAt_ ? Hint{} : turn_.hint(); }

 private:
  enum : uint8_t { kDone = 1 };
  void round(Ctx& x);
  uint8_t steps_[kMaxSteps] = {};
  int len_ = 3, won_[2] = {}, last_ = 0;
  uint8_t tag_ = 0;
  PatternTurn turn_;
  uint32_t showAt_ = 0, againAt_ = 0;
  bool done_ = false;
};

// A star flies between two devices. Press its color as it lands to throw it back.
class StarToss : public PartyGame {
 public:
  uint32_t digest() const override { return rally_ * 1000 + misses_ * 100 + holder_ * 10 + color_; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  Hint want() const override;

 private:
  enum : uint8_t { kThrow = 1, kDrop = 2 };
  void launch(Ctx& x);
  uint32_t flight() const { return rally_ > 24 ? 600 : 1300 - rally_ * 28u; }
  int holder_ = 0, color_ = 0, rally_ = 0, misses_ = 0;
  uint8_t tag_ = 0;
  uint32_t at_ = 0, dropAt_ = 0;
  bool sent_ = false, mine_ = false, landed_ = false;
};

// Make a pattern for your friend, then repeat theirs. Three mistakes lose.
class PatternDuel : public PartyGame {
 public:
  uint32_t digest() const override { return turns_ * 1000 + len_ * 100 + lives_[0] * 10 + lives_[1]; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  bool busy(Ctx& x) const override { return tellAt_ && x.now - tellAt_ < 1400; }
  Hint want() const override;

 private:
  enum : uint8_t { kPattern = 1, kResult = 2 };
  uint8_t steps_[kMaxSteps] = {}, mine_[kMaxSteps] = {};
  int maker_ = 0, len_ = 3, turns_ = 0, lives_[2] = {}, n_ = 0;
  bool answering_ = false, right_ = false, sent_ = false, iMake_ = false;
  PatternTurn turn_;
  uint32_t tellAt_ = 0, sendAt_ = 0;
};

// Paint a picture and send it across.
class StarMail : public PartyGame {
 public:
  uint32_t digest() const override { return mails_; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  bool busy(Ctx&) const override { return showing_; }
  Hint want() const override;

 private:
  enum : uint8_t { kPicture = 1 };
  void post(Ctx& x);
  Picture mine_, theirs_;
  int n_ = 0;
  uint32_t mails_ = 0, showAt_ = 0, flyAt_ = 0;
  bool showing_ = false;
};

// Secret Letters, sent to a friend.
class LetterMail : public PartyGame {
 public:
  uint32_t digest() const override { return mails_; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  bool busy(Ctx&) const override { return inbox_.reading(); }
  Hint want() const override;

 private:
  enum : uint8_t { kWord = 1 };
  WordPad mine_, inbox_;
  uint32_t mails_ = 0, flyAt_ = 0;
};

class FourLink : public PartyGame {
 public:
  uint32_t digest() const override;

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  bool busy(Ctx& x) const override { return last_ >= 0 && x.now - at_ < 350; }
  Hint want() const override;

 private:
  enum : uint8_t { kPut = 1 };
  FourBoard b_;
  int turn_ = 0, last_ = -1, moves_ = 0, sentFor_ = -1, winner_ = -1;
  uint32_t at_ = 0;
  bool mine_ = false;
};

// The pattern visits each device in turn. Repeat it, add a step, pass it on.
class PassItAlong : public PartyGame {
 public:
  uint32_t digest() const override { return len_ * 1000 + misses_ * 100 + turn_; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  void onLeft(Ctx& x, int who) override;
  bool busy(Ctx& x) const override { return hopAt_ && x.now - hopAt_ < 700; }
  Hint want() const override;

 private:
  enum : uint8_t { kAdd = 1, kMiss = 2 };
  void hop(Ctx& x);
  uint8_t steps_[kMaxSteps] = {};
  int len_ = 0, turn_ = 0, misses_ = 0;
  uint8_t tag_ = 0;
  // local
  enum { Hop, Answer, Add, Sent } phase_ = Hop;
  bool mine_ = false, oops_ = false;
  PatternTurn ans_;
  uint32_t hopAt_ = 0, at_ = 0;
};

// Pass the star on before the music stops. Everyone has three lives.
class HotStar : public PartyGame {
 public:
  uint32_t digest() const override;

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  void onLeft(Ctx& x, int who) override;
  bool busy(Ctx& x) const override { return burnAt_ && x.now - burnAt_ < 1800; }
  Hint want() const override;

 private:
  enum : uint8_t { kPass = 1, kStop = 2 };
  bool in(const Ctx& x, int i) const { return x.party.isAlive(i) && lives_[i] > 0; }
  int nextIn(const Ctx& x, int from) const;
  bool settle(Ctx& x);  // true when only one player is left
  int holder_ = 0, color_ = 0, passes_ = 0, lives_[kMaxParty] = {};
  uint8_t tag_ = 0, music_ = 0;
  // local
  uint32_t startAt_ = 0, stopAfter_ = 0, burnAt_ = 0, tickAt_ = 0, lockAt_ = 0, gotAt_ = 0;
  int burned_ = -1, sentTag_ = -1;
  bool mine_ = false, stopSent_ = false, high_ = false;
};

// Everyone repeats the same pattern. A mistake puts your stars to sleep.
class LastStar : public PartyGame {
 public:
  uint32_t digest() const override { return len_ * 1000 + in_; }

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  void onMove(Ctx& x, const PartyEvent& e) override;
  void onLeft(Ctx& x, int who) override;
  bool busy(Ctx& x) const override { return tellAt_ && x.now - tellAt_ < 1300; }
  Hint want() const override { return turn_.hint(); }

 private:
  enum : uint8_t { kDone = 1, kMiss = 2 };
  void round(Ctx& x);
  void settle(Ctx& x);
  uint8_t steps_[kMaxSteps] = {};
  int len_ = 3;
  Mask in_ = 0, done_ = 0, missed_ = 0;
  uint8_t tag_ = 0;
  PatternTurn turn_;
  uint32_t tellAt_ = 0;
  bool started_ = false;
};

}  // namespace rtp
