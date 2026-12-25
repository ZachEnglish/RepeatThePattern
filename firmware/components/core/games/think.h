// Puzzles.
#pragma once
#include "../game.h"

namespace rtp {

// A repeating pattern with its next star missing.
class WhatComesNext : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  void puzzle(Ctx& x);
  uint8_t unit_[4] = {};
  int period_ = 2, shown_ = 5, score_ = 0, misses_ = 0;
  enum { Ask, Yes, No } phase_ = Ask;
  uint32_t at_ = 0;
};

// Find three hidden colors in seven guesses.
class SecretCode : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  static constexpr int kPegs = 3, kGuesses = 7;
  uint8_t code_[kPegs] = {}, guess_[kGuesses][kPegs] = {}, right_[kGuesses] = {}, near_[kGuesses] = {};
  int row_ = 0, peg_ = 0;
  uint32_t doneAt_ = 0;
};

// Ten hidden pairs. The heart picks a column and the number of taps picks the row.
class MemoryMatch : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  uint8_t color_[kStars] = {};
  bool found_[kStars] = {};
  int col_ = -1, taps_ = 0, first_ = -1, second_ = -1, turns_ = 0, left_ = 10;
  uint32_t tapAt_ = 0, showAt_ = 0;
};

// The rules of four in a row on five columns of four. Shared with the two-device version.
struct FourBoard {
  int8_t cell[kStars];
  uint8_t line = 0;      // set when won
  int won[4] = {};
  void clear();
  int drop(int col, int who);  // returns the star, or -1 if the column is full
  bool wins(int who);
  bool full() const;
  void draw(Ctx& x, int fallingStar, uint32_t since) const;
};
extern const Color kFourSide[2];

class FourInARow : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  FourBoard b_;
  int turn_ = 0, last_ = -1;
  uint32_t at_ = 0, endAt_ = 0;
};

// One star changes color while the board blinks. Press the heart under it.
class WhatChanged : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  enum Phase { Look, Dark, Ask, Tell };
  void picture(Ctx& x);
  int8_t pic_[kStars] = {};
  int star_ = 0, was_ = 0, score_ = 0, misses_ = 0;
  bool right_ = false;
  Phase phase_ = Look;
  uint32_t at_ = 0;
};

}  // namespace rtp
