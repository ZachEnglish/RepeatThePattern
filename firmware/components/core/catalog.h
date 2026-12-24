// Every game, and which heart opens it.
#pragma once
#include "game.h"

namespace rtp {

enum GameId : uint8_t {
  kRepeat = 1, kHeartChords, kTapAndHold, kSillyUnicorn, kBackwards, kEarsOnly, kPassItOn,
  kFallingStars, kFingerTwister, kRocket, kStarPop,
  kWhatComesNext, kSecretCode, kMemoryMatch, kFourInARow, kWhatChanged,
  kPaint, kMusicLoop, kColorPotions, kSecretLetters, kNightLight, kStarSign,
  kSeerAndMaker, kHalfAndHalf, kStarToss, kPatternDuel, kStarMail, kRace,
  kPassItAlong, kFivePartBand, kHotStar, kLastStar,
  kFriendsSky, kFourLink, kLetterMail,
};

// The game picker. Column = heart, order = number of taps. Up to eight per heart: taps 5 to 8
// go round the same four stars again in a paler color. To move a game, move its name here;
// nothing else depends on the order. 0 = empty.
constexpr int kPerHeart = 8;
extern const uint8_t kPicker[kHearts][kPerHeart];

}  // namespace rtp
