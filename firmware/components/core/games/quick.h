// Games of timing and reaction.
#pragma once
#include "../game.h"

namespace rtp {

// Stars drop in time with a tune. Catching one plays its note.
class FallingStars : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  void startSong(Ctx& x, int song);
  int song_ = 0, first_ = 0, score_ = 0, misses_ = 0, laps_ = 0;
  uint32_t zero_ = 0, beat_ = 600, landAt_ = 0, now_ = 0, missAt_ = 0, hitAt_ = 0;
  int hitHeart_ = -1;
};

// Hold and release hearts to match the glowing columns.
class FingerTwister : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  void change(Ctx& x);
  Mask goal_ = 0;
  int score_ = 0, misses_ = 0;
  uint32_t at_ = 0, limit_ = 0, matchAt_ = 0;
  bool matched_ = false, rest_ = true;
};

// Hold to climb, let go on the gold star.
class Rocket : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  enum Phase { Ready, Fly, Landed, Missed };
  void next(Ctx& x);
  int level_ = 0, misses_ = 0, target_ = 0, size_ = 3, at_ = 0;
  uint32_t t0_ = 0, stepMs_ = 200;
  Phase phase_ = Ready;
};

// Press the color that lights up before it fades.
class StarPop : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  void spawn(Ctx& x);
  int star_ = 0, heart_ = 0, score_ = 0, misses_ = 0;
  uint32_t t0_ = 0, life_ = 0, gap_ = 0;
  bool on_ = false, popped_ = false;
};

}  // namespace rtp
