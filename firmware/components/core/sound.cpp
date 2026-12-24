#include "sound.h"

namespace rtp {

// C pentatonic, so any order of hearts sounds pleasant. Small passive buzzers are loudest from
// about 1 kHz up, hence the sixth octave.
static constexpr uint16_t kHz[kHearts] = {1047, 1175, 1319, 1568, 1760};

uint16_t heartHz(int heart) { return heart >= 0 && heart < kHearts ? kHz[heart] : 0; }

void Sound::play(const Note* notes, int n) {
  if (n > 24) n = 24;
  for (int i = 0; i < n; i++) q_[i] = notes[i];
  n_ = n;
  i_ = 0;
  fresh_ = true;
}

void Sound::update(uint32_t now) {
  if (i_ >= n_) return;
  if (fresh_) {
    start_ = now;
    fresh_ = false;
  }
  while (i_ < n_ && now - start_ >= q_[i_].ms) {
    start_ += q_[i_].ms;
    i_++;
  }
}

void Sound::chord(Mask m, uint16_t ms) {
  int n = countBits(m);
  if (!n) return;
  Note out[12];
  int k = 0;
  uint16_t each = static_cast<uint16_t>(ms / (n * (n > 1 ? 2 : 1)));
  for (int rep = 0; rep < (n > 1 ? 2 : 1); rep++)
    for (int i = 0; i < kHearts; i++)
      if (m & bit(i)) out[k++] = {kHz[i], each};
  play(out, k);
}

void Sound::good() {
  static constexpr Note n[] = {{1568, 70}, {2093, 110}};
  play(n);
}
void Sound::miss() {
  static constexpr Note n[] = {{392, 160}, {330, 260}};
  play(n);
}
void Sound::win() {
  static constexpr Note n[] = {{1047, 110}, {1319, 110}, {1568, 110}, {2093, 220}, {1568, 110}, {2093, 380}};
  play(n);
}
void Sound::lose() {
  static constexpr Note n[] = {{784, 180}, {659, 180}, {523, 360}};
  play(n);
}

void Sound::signTune(int which) {
  static constexpr Note t[kSignTunes][5] = {
      {{1047, 120}, {1319, 120}, {1568, 120}, {2093, 260}, {0, 1}},
      {{2093, 120}, {1568, 120}, {1319, 120}, {1568, 260}, {0, 1}},
      {{1319, 90}, {1319, 90}, {1760, 180}, {1568, 90}, {1760, 220}},
      {{1568, 160}, {1175, 80}, {1568, 160}, {1175, 80}, {2093, 260}},
      {{1047, 70}, {1175, 70}, {1319, 70}, {1568, 70}, {1760, 300}}};
  if (which >= 0 && which < kSignTunes) play(t[which]);
}

}  // namespace rtp
