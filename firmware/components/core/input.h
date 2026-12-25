// Turns the raw button levels into presses, releases and heart combinations.
#pragma once
#include "types.h"

namespace rtp {

class Input {
 public:
  // Call once per frame. raw has a bit set for each heart that is down right now.
  void update(uint32_t now, Mask raw);

  Mask held() const { return ignore_ ? 0 : held_; }
  Mask down() const { return ignore_ ? 0 : down_; }  // went down this frame
  Mask up() const { return ignore_ ? 0 : up_; }      // let go this frame
  // A combination counts when every heart is released, so they need not go down together.
  Mask chord() const { return ignore_ ? 0 : chord_; }
  uint32_t chordMs() const { return chordMs_; }
  // How long exactly this set of hearts has been held.
  uint32_t steadyMs() const { return ignore_ || !held_ ? 0 : now_ - changed_; }
  uint32_t heldMs(int heart) const { return now_ - downAt_[heart]; }
  Mask unionSoFar() const { return ignore_ ? 0 : union_; }

  // Ignore everything until all hearts are let go.
  void swallow() {
    ignore_ = held_ != 0 || rawSeen_ != 0;
    down_ = up_ = chord_ = 0;
  }
  uint32_t lastActivity() const { return activity_; }
  void touch(uint32_t now) { activity_ = now; }

 private:
  static constexpr uint32_t kDebounceMs = 15;
  uint32_t now_ = 0, changed_ = 0, activity_ = 0, start_ = 0, chordMs_ = 0;
  uint32_t rawAt_[kHearts] = {}, downAt_[kHearts] = {};
  Mask rawSeen_ = 0, held_ = 0, down_ = 0, up_ = 0, chord_ = 0, union_ = 0;
  bool ignore_ = false;
};

// Reads single taps, double taps and long holds of one heart at a time.
class TapReader {
 public:
  enum Kind : uint8_t { Tap, Double, Hold };
  struct Result {
    int8_t heart = -1;
    Kind kind = Tap;
  };
  static constexpr uint32_t kHoldMs = 450;
  static constexpr uint32_t kGapMs = 300;

  void reset() { *this = TapReader(); }
  void update(uint32_t now, const Input& in);
  bool next(Result& r);
  bool idle() const { return cur_ < 0 && pending_ < 0 && !n_; }  // nothing half read

 private:
  void emit(int heart, Kind k);
  Result q_[4];
  int n_ = 0;
  int cur_ = -1, pending_ = -1;
  bool second_ = false, held_ = false;
  uint32_t downAt_ = 0, upAt_ = 0;
};

}  // namespace rtp
