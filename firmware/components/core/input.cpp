#include "input.h"

namespace rtp {

void Input::update(uint32_t now, Mask raw) {
  now_ = now;
  raw &= kAllHearts;
  down_ = up_ = chord_ = 0;
  for (int i = 0; i < kHearts; i++) {
    Mask b = bit(i);
    if ((raw ^ rawSeen_) & b) {
      rawAt_[i] = now;
      rawSeen_ ^= b;
    }
    // Presses register at once so the game feels quick; the bounce that follows is ignored
    // because a change is only accepted kDebounceMs after the last accepted one.
    bool want = rawSeen_ & b, have = held_ & b;
    if (want == have) continue;
    if (want ? now - downAt_[i] < kDebounceMs * 2 && downAt_[i] : now - rawAt_[i] < kDebounceMs) continue;
    held_ ^= b;
    changed_ = now;
    activity_ = now;
    if (want) {
      if (!union_) start_ = now;
      down_ |= b;
      union_ |= b;
      downAt_[i] = now;
    } else {
      up_ |= b;
    }
  }
  if (!held_ && union_) {
    chord_ = union_;
    chordMs_ = now - start_;
    union_ = 0;
    if (ignore_) {
      ignore_ = false;
      chord_ = up_ = down_ = 0;
    }
  } else if (ignore_ && !held_ && !rawSeen_) {
    ignore_ = false;
  }
}

void TapReader::emit(int heart, Kind k) {
  if (n_ < 4) {
    q_[n_].heart = static_cast<int8_t>(heart);
    q_[n_++].kind = k;
  }
}

void TapReader::update(uint32_t now, const Input& in) {
  for (int h = 0; h < kHearts; h++) {
    if (!(in.down() & bit(h))) continue;
    if (cur_ >= 0 && !held_) emit(cur_, second_ ? Double : Tap);  // rolled onto the next heart
    second_ = pending_ == h;
    if (pending_ >= 0 && !second_) emit(pending_, Tap);
    pending_ = -1;
    cur_ = h;
    held_ = false;
    downAt_ = now;
  }
  if (cur_ >= 0) {
    if (!held_ && !second_ && now - downAt_ >= kHoldMs) {
      held_ = true;
      emit(cur_, Hold);
    }
    if (!(in.held() & bit(cur_))) {
      if (!held_) {
        if (second_)
          emit(cur_, Double);
        else
          pending_ = cur_, upAt_ = now;
      }
      cur_ = -1;
    }
  }
  if (pending_ >= 0 && now - upAt_ > kGapMs) {
    emit(pending_, Tap);
    pending_ = -1;
  }
}

bool TapReader::next(Result& r) {
  if (!n_) return false;
  r = q_[0];
  for (int i = 1; i < n_; i++) q_[i - 1] = q_[i];
  n_--;
  return true;
}

}  // namespace rtp
