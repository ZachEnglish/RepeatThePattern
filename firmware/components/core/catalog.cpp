#include "catalog.h"

#include "games/create.h"
#include "games/friends.h"
#include "games/quick.h"
#include "games/repeat.h"
#include "games/think.h"

namespace rtp {

// clang-format off
const uint8_t kPicker[kHearts][kPerHeart] = {
    /* Red: Repeat    */ {kRepeat, kHeartChords, kTapAndHold, kSillyUnicorn, kBackwards, kEarsOnly, kPassItOn, 0},
    /* Blue: Quick    */ {kFallingStars, kFingerTwister, kRocket, kStarPop, kHotStar, kRace, 0, 0},
    /* Green: Think   */ {kWhatComesNext, kSecretCode, kMemoryMatch, kFourInARow, kWhatChanged, kFourLink, kPatternDuel, 0},
    /* Yellow: Create */ {kPaint, kMusicLoop, kColorPotions, kSecretLetters, kNightLight, kStarSign, kLetterMail, 0},
    /* White: Friends */ {kSeerAndMaker, kStarToss, kStarMail, kPassItAlong, kHalfAndHalf, kFivePartBand, kLastStar, kFriendsSky},
};
// clang-format on

namespace {

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T());
}
template <bool Chords, bool Kinds, bool Back, bool Ears>
std::unique_ptr<Game> repeat() {
  RepeatRules r;
  r.chords = Chords, r.kinds = Kinds, r.backwards = Back, r.ears = Ears;
  return std::unique_ptr<Game>(new Repeat(r));
}
template <Together::Mode M>
std::unique_ptr<Game> together() {
  return std::unique_ptr<Game>(new Together(M));
}

constexpr GameDef kGames[] = {
    {kRepeat, 1, 1, "Repeat The Pattern",
     "r................... rb.................. rbg................. rbgy................", repeat<0, 0, 0, 0>},
    {kHeartChords, 1, 1, "Heart Chords",
     "r................... r.....b.y........... r.....b.y..g........ r.....b.y..g...r...w", repeat<1, 0, 0, 0>},
    {kTapAndHold, 1, 1, "Tap and Hold",
     "r................... rb.................. r................... rb.................. rb.................. rb..................",
     repeat<0, 1, 0, 0>},
    {kSillyUnicorn, 1, 1, "Silly Unicorn",
     "rbgy................ .................... rbry................ ..r.................", make<SillyUnicorn>},
    {kBackwards, 1, 1, "Backwards",
     "rbgy................ ...y................ ..gy................ .bgy................", repeat<0, 0, 1, 0>},
    {kEarsOnly, 1, 1, "Ears Only",
     ".....w.............. ......w............. .......w............ ........w...........", repeat<0, 0, 0, 1>},
    {kPassItOn, 1, 1, "Pass It On",
     "k................... kp.................. kpk................. kpkp................", make<PassItOn>},
    {kFallingStars, 1, 1, "Falling Stars",
     "r................... .y...r.............. ..g...y...r......... .......g...y...r....", make<FallingStars>},
    {kFingerTwister, 1, 1, "Finger Twister",
     "r....r....r....r.... r.g..r.g..r.g..r.g.. ..g....g....g....g.. ..g.w..g.w..g.w..g.w", make<FingerTwister>},
    {kRocket, 1, 1, "Rocket",
     "..o...............w. ..o..........w....r. ..o.....w....r...... ..w....r............", make<Rocket>},
    {kStarPop, 1, 1, "Star Pop",
     "......b............. .b...b.b...b........ .............g...... ........g...g.g...g.", make<StarPop>},
    {kWhatComesNext, 1, 1, "What Comes Next?",
     "ryry................ ryryw............... ryry................ ryryr...............", make<WhatComesNext>},
    {kSecretCode, 1, 1, "Secret Code",
     "rby................. rby.r............... rby.rrgb............ rby.rrgbg...........", make<SecretCode>},
    {kMemoryMatch, 1, 1, "Memory Match",
     "......g............. ......g......g...... .................... ...b................", make<MemoryMatch>},
    {kFourInARow, 1, 1, "Four in a Row",
     "...............op... ...........o...op... ......o....o...opp.. .o....o....o...opp..", make<FourInARow>},
    {kWhatChanged, 1, 1, "What Changed?",
     "r..b...g..y......w.. .................... r..b...k..y......w.. r..b...g..y......w..", make<WhatChanged>},
    {kPaint, 1, 1, "Paint",
     "kpk................. kpkpkpkp............ kpkpkpkpkpkpkp...... kpkpkpkpkpkpkpkpkpkp", make<Paint>},
    {kMusicLoop, 1, 1, "Music Loop",
     "r................... .......g............ .............y...... .......g........b...", make<MusicLoop>},
    {kColorPotions, 1, 1, "Color Potions",
     "...............rb... ..........rb...rb... ......pp...rb....... ..pp...pp...........", make<ColorPotions>},
    {kSecretLetters, 1, 1, "Secret Letters",
     "r.b................. r.b...g.y........... r.b...g.y.r...w..... r.b...g.y.r...w..g..", make<SecretLetters>},
    {kNightLight, 1, 1, "Night Light",
     "o.o.o.o.o.o.o.o.o.o. .o.o.o.o.o.o.o.o.o.o", make<NightLight>},
    {kStarSign, 1, 1, "Star Sign",
     "..k...kkk..kkk...k.. ..p...ppp..ppp...p.. ..o...ooo..ooo...o..", make<StarSignMaker>},
    {kSeerAndMaker, 1, 2, "Seer and Maker",
     "rbg.............w... ....w.............wr ....w............wrb ....w...........wrbg", together<Together::Seer>},
    {kHalfAndHalf, 1, 2, "Half and Half",
     "rwgw................ wbwy................ rwgw................ rbgy................", together<Together::Half>},
    {kStarToss, 1, 2, "Star Toss",
     "............g....... .......g............ ..g................. .................... ..b................. .......b............",
     make<StarToss>},
    {kPatternDuel, 1, 2, "Pattern Duel",
     "r................... rby................. rbyg................ .....rbyg........... ...............rbyg.", make<PatternDuel>},
    {kStarMail, 1, 2, "Star Mail",
     "......k.k..kkk...k.. .k.k..kkk...k....... ..k................. ....................", make<StarMail>},
    {kRace, 1, 2, "Race",
     "r........p.......... rb.......p.p........ rbg......p.p........ rbgy.....p.p........", make<Race>},
    {kPassItAlong, 1, 5, "Pass It Along",
     "...............o.... ................o... .................o.. ..................o.", make<PassItAlong>},
    {kFivePartBand, 1, 5, "Five-Part Band",
     "r....r....r....r.... .b....b....b....b... ..g....g....g....g.. ...y....y....y....y.", together<Together::Band>},
    {kHotStar, 1, 5, "Hot Star",
     "..r...rrr...r....... .................... ..y...yyy...y....... ....................", make<HotStar>},
    {kLastStar, 1, 5, "Last Star Shining",
     "...............rbgyw ...............r.gyw ...............r.g.w ...............r....", make<LastStar>},
    {kFriendsSky, 1, 1, "Friends Sky",
     "k.....p............. k.....p......b...... k.....p..y...b...... k.....p..y...b....g.", make<FriendsSky>},
    {kFourLink, 1, 2, "Four in a Row, two devices",
     "o..............po... o....o.........po... o....o....o....pop.. o....o....o....pop.p", make<FourLink>},
    {kLetterMail, 1, 2, "Letter Mail",
     "..........r.g....... .....r.g............ r.g................. ....................", make<LetterMail>},
};
constexpr int kCount = sizeof kGames / sizeof kGames[0];

}  // namespace

int gameCount() { return kCount; }
const GameDef& gameAt(int i) { return kGames[i]; }
const GameDef* findGame(int id) {
  for (auto& g : kGames)
    if (g.id == id) return &g;
  return nullptr;
}

}  // namespace rtp
