// What a game is, and the pieces games share.
#pragma once
#include <memory>

#include "input.h"
#include "party.h"
#include "platform.h"
#include "sound.h"
#include "types.h"

namespace rtp {

// Every value is a slider position, 0..3 (0..2 for clue and coop).
struct Settings {
  uint8_t version = 1;
  uint8_t colors = 2;  // 2, 3, 4, 5 hearts
  uint8_t goal = 1;    // 4, 10, 15, 20 steps
  uint8_t speed = 1;   // slow, medium, fast, speeds up
  uint8_t sound = 2;   // off, soft, medium, loud
  uint8_t light = 2;   // night, low, medium, high
  uint8_t clue = 1;    // where the pattern shows: above its heart, filling the sky, one star
  uint8_t coop = 1;    // Seer and Maker: easy, medium, hard

  int colorCount() const { return colors + 2; }
  int goalSteps() const {
    static constexpr uint8_t g[] = {4, 10, 15, 20};
    return g[goal & 3];
  }
  // Time for one step of a pattern of the given length.
  uint32_t stepMs(int length) const {
    switch (speed) {
      case 0: return 800;
      case 1: return 560;
      case 2: return 340;
      default: return length > 20 ? 260 : 680 - 21u * length;
    }
  }
  void clean();  // forces every value into range
  uint32_t pack() const;
  static Settings unpack(uint32_t v);
};

constexpr int kMaxGames = 64;

// Small things worth keeping while the power is off.
class Keeper {
 public:
  explicit Keeper(Platform& p) : p_(p) {}
  void begin();
  uint8_t best(int game) const { return scores_[game % kMaxGames]; }
  // Returns true for a new record. Zero is never a record.
  bool submit(int game, int score, bool lowerIsBetter = false);
  bool load(const char* key, void* d, size_t n) { return p_.load(key, d, n); }
  void save(const char* key, const void* d, size_t n) { p_.save(key, d, n); }

 private:
  Platform& p_;
  uint8_t scores_[kMaxGames] = {};
};

struct Friend {
  uint32_t id = 0;
  uint8_t color = 0;
  uint8_t tune = 0;
  uint8_t pad[2] = {};
};
struct FriendBook {
  Friend f[kStars];
};

struct Ctx {
  uint32_t now = 0;  // stands still while a game is paused
  Input& in;
  Canvas& c;
  Sound& snd;
  Rng& rng;
  Settings& set;  // in a party game, the leader's settings
  Keeper& keep;
  Party& party;
  int id = 0;  // this game's number
};

// What a perfect player would press now. The tests play every game with it.
struct Hint {
  Mask mask = 0;  // 0 = nothing to press yet
  uint8_t taps = 1;
  uint16_t holdMs = 70;
  bool live = false;  // hold exactly this set of hearts from now on
};

class Game {
 public:
  virtual ~Game() = default;
  virtual void begin(Ctx& x) = 0;
  virtual void tick(Ctx& x) = 0;
  virtual Hint hint() const { return {}; }
  virtual bool keepAwake() const { return false; }
  virtual bool wantsSleep() const { return false; }
  virtual bool over() const { return false; }  // showing the final score
};

struct GameDef {
  uint8_t id;     // never reuse or renumber: saved scores and other devices rely on it
  uint8_t rules;  // party games: bump when the meaning of its moves changes
  uint8_t players;  // most devices, 1 = no party
  const char* name;
  const char* preview;  // frames of 20 letters: r b g y w hearts, p purple, k pink, o gold, . off
  std::unique_ptr<Game> (*make)();
};

const GameDef* findGame(int id);
int gameCount();
const GameDef& gameAt(int i);

// The end of a round: a light show, then the score in gold with the best score twinkling.
// Any press after that starts again.
class Finale {
 public:
  void start(Ctx& x, bool won, int score, int best);
  // For games with no score: just the light show, in one color.
  void show(Ctx& x, bool won, Color c);
  bool active() const { return active_; }
  // Returns true when the player wants another round.
  bool tick(Ctx& x);
  void stop() { active_ = false; }
  void resume() { active_ = true; }
  bool waiting(uint32_t now) const { return active_ && now - at_ > kShowMs; }

 private:
  static constexpr uint32_t kShowMs = 1900;
  bool active_ = false, won_ = false, scored_ = false;
  int score_ = 0, best_ = 0;
  Color tint_;
  uint32_t at_ = 0;
};

// A solo game with rounds: does the finale and the restart.
class SoloGame : public Game {
 public:
  void begin(Ctx& x) final {
    fin_.stop();
    reset(x);
  }
  void tick(Ctx& x) final;
  Hint hint() const final {
    if (!fin_.active()) return want();
    Hint h;
    if (ready_) h.mask = 1;
    return h;
  }
  bool over() const final { return fin_.active(); }

 protected:
  virtual void reset(Ctx& x) = 0;
  virtual void play(Ctx& x) = 0;
  virtual Hint want() const { return {}; }
  void finish(Ctx& x, bool won, int score, bool lowerIsBetter = false);
  Finale fin_;

 private:
  bool ready_ = false;
};

// A game played by a party. Shared state may only change inside onMove(), which every device
// runs with the same moves in the same order.
class PartyGame : public Game {
 public:
  void begin(Ctx& x) final;
  void tick(Ctx& x) final;
  Hint hint() const final {
    if (!fin_.active()) return want();
    Hint h;
    if (ready_) h.mask = 1;
    return h;
  }
  bool over() const final { return fin_.active(); }
  // A number that must match on every device once all moves have arrived.
  virtual uint32_t digest() const { return 0; }

 protected:
  static constexpr uint8_t kAgain = 255;
  virtual void reset(Ctx& x) = 0;  // use shared_ for anything random
  virtual void play(Ctx& x) = 0;
  virtual void onMove(Ctx& x, const PartyEvent& e) = 0;
  virtual void onLeft(Ctx&, int) {}
  virtual bool busy(Ctx&) const { return false; }  // still animating: hold further moves back
  virtual Hint want() const { return {}; }
  void finish(Ctx& x, bool won, int score) {
    fin_.start(x, won, score, 0);
  }
  Rng shared_;
  Finale fin_;
  int round_ = 0;

 private:
  bool ready_ = false, asked_ = false;
};

// Random pattern colors, never more than three of the same in a row.
int nextColor(Rng& r, int colors, const uint8_t* soFar, int n);

// Two pattern steps per byte.
void packSteps(const uint8_t* steps, int n, uint8_t* out);
void unpackSteps(const uint8_t* in, int n, uint8_t* steps);

// The red flash for a wrong press.
void drawMiss(Ctx& x, uint32_t since);

}  // namespace rtp
