// One note at a time, because that is all the buzzer can do.
#pragma once
#include "types.h"

namespace rtp {

struct Note {
  uint16_t hz;  // 0 = rest
  uint16_t ms;
};

uint16_t heartHz(int heart);

class Sound {
 public:
  void play(const Note* notes, int n);  // replaces whatever is playing
  template <int N>
  void play(const Note (&notes)[N]) {
    play(notes, N);
  }
  void tone(uint16_t hz, uint16_t ms) {
    Note n{hz, ms};
    play(&n, 1);
  }
  void heart(int h, uint16_t ms = 180) { tone(heartHz(h), ms); }
  // Plays the notes of a combination quickly one after another.
  void chord(Mask m, uint16_t ms = 220);
  void good();
  void miss();
  void win();
  void lose();
  void signTune(int which);
  void stop() { n_ = i_ = 0; }
  void update(uint32_t now);
  uint16_t hz() const { return i_ < n_ ? q_[i_].hz : 0; }
  bool busy() const { return i_ < n_; }

 private:
  Note q_[24] = {};
  int n_ = 0, i_ = 0;
  uint32_t start_ = 0;
  bool fresh_ = false;
};

constexpr int kSignTunes = 5;

}  // namespace rtp
