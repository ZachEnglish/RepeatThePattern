// The classic game and its twists: the device shows a pattern, the player repeats it.
#pragma once
#include "../game.h"

namespace rtp {

constexpr int kMaxSteps = 20;

struct Step {
  Mask mask = 0;
  uint8_t kind = TapReader::Tap;
};

struct RepeatRules {
  bool chords = false;     // some steps are two hearts
  bool kinds = false;      // taps, double taps and holds
  bool backwards = false;  // answer from the end
  bool ears = false;       // notes only
};

// Draws one step of a pattern where the settings say it should appear.
void drawStep(Ctx& x, int index, Mask m, int level, bool rows);

class Repeat : public SoloGame {
 public:
  explicit Repeat(RepeatRules r) : r_(r) {}

 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  enum Phase { Rest, Show, Turn, Good, Bad };
  void go(Ctx& x, Phase p) { phase_ = p, at_ = x.now, shown_ = -1; }
  void grow(Ctx& x);
  int expected() const { return r_.backwards ? len_ - 1 - pos_ : pos_; }
  uint32_t length(const Ctx& x, int i) const;  // how long step i takes to show
  void sing(Ctx& x, const Step& s, uint32_t ms);
  void answer(Ctx& x, Mask m, uint8_t kind);
  void drawFound(Ctx& x);
  RepeatRules r_;
  Step steps_[kMaxSteps];
  int len_ = 0, pos_ = 0, misses_ = 0, shown_ = -1, goal_ = 10, colors_ = 4;
  Phase phase_ = Rest;
  uint32_t at_ = 0, stepAt_ = 0, pressAt_ = 0;
  Mask pressed_ = 0;
  TapReader taps_;
};

// Two players share one device. Each repeats the pattern and adds one step.
class PassItOn : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  uint8_t steps_[kMaxSteps] = {};
  int len_ = 0, pos_ = 0, turn_ = 0;
  bool passing_ = false;
  uint32_t at_ = 0;
};

// The child makes the pattern and the unicorn repeats it, sometimes wrongly.
class SillyUnicorn : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  enum Phase { Make, Copy, Judge, Tell };
  void go(Ctx& x, Phase p) { phase_ = p, at_ = x.now, shown_ = -1; }
  uint8_t made_[kMaxSteps] = {}, copy_[kMaxSteps] = {};
  int len_ = 3, n_ = 0, score_ = 0, misses_ = 0, shown_ = -1, wrongAt_ = -1;
  bool right_ = false;
  Phase phase_ = Make;
  uint32_t at_ = 0;
};

}  // namespace rtp
