// Making things: pictures, tunes, colors and secret words.
#pragma once
#include "../game.h"

namespace rtp {

struct Picture {
  uint8_t cell[kStars] = {};  // the hearts that made each star's color
  void draw(Canvas& c, int level = 200) const {
    for (int i = 0; i < kStars; i++) c.set(i, dim(mixColor(cell[i]), level));
  }
};

// Each press colors the next star. Two hearts together make a mixed color.
class Paint : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override;

 private:
  Picture p_;
  int n_ = 0;
  uint32_t at_ = 0;
};

// The rows are four beats going round. A heart adds or removes its note on the current beat.
class MusicLoop : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override { return Hint{bit(row_ % kHearts)}; }
  bool keepAwake() const override { return false; }

 private:
  uint8_t beat_[kRows] = {};
  int row_ = 0;
  uint32_t at_ = 0;
  bool dirty_ = false;
};

// Which two hearts make this color?
class ColorPotions : public SoloGame {
 protected:
  void reset(Ctx& x) override;
  void play(Ctx& x) override;
  Hint want() const override;

 private:
  void brew(Ctx& x);
  Mask goal_ = 0, got_ = 0;
  int score_ = 0, misses_ = 0;
  enum { Ask, Yes, No } phase_ = Ask;
  uint32_t at_ = 0;
};

// The heart code: every letter is a set of hearts. The printed card in docs/ is made from this.
constexpr int kLetters = 26;
extern const Mask kLetterCode[kLetters];
constexpr Mask kLetterSpace = 0b11011;  // red + blue + yellow + white
constexpr Mask kLetterErase = 0b11101;  // red + green + yellow + white
constexpr Mask kLetterHeart = 0b10111;  // red + blue + green + white
constexpr Mask kLetterDone = kAllHearts;
char letterOf(Mask m);  // 0 if the set means nothing

constexpr int kMaxWord = 16;
struct Word {
  uint8_t n = 0;
  uint8_t letter[kMaxWord] = {};
};

// Typing and reading a word, used alone and by Letter Mail.
class WordPad {
 public:
  void clear() { w_ = Word(), reading_ = false; }
  void read(Ctx& x, const Word& w);
  // Returns true once: when typing, the word is finished; when reading, it has been read.
  bool tick(Ctx& x);
  bool reading() const { return reading_; }
  const Word& word() const { return w_; }

 private:
  Word w_;
  bool reading_ = false;
  int at_ = 0;
  uint32_t since_ = 0, noAt_ = 0;
};

class SecretLetters : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override;

 private:
  WordPad pad_;
};

// Slow warm colors that fade out, then the device sleeps.
class NightLight : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override { return Hint{bit(Yellow)}; }
  bool keepAwake() const override { return !done_; }
  bool wantsSleep() const override { return done_; }

 private:
  int mood_ = Yellow;
  uint32_t start_ = 0;
  bool done_ = false;
};

// Choose the two-heart color and tune that announce this device to friends.
class StarSignMaker : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override;

 private:
  enum { Color2, Tune, Done } phase_ = Color2;
  StarSign s_;
  int last_ = -1;
  uint32_t at_ = 0;
};

// One star for every device this one has played with.
class FriendsSky : public Game {
 public:
  void begin(Ctx& x) override;
  void tick(Ctx& x) override;
  Hint hint() const override { return Hint{bit(Red)}; }

 private:
  FriendBook b_;
  int picked_ = -1;
  uint32_t at_ = 0;
};

}  // namespace rtp
