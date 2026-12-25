// Everything around the games: the picker, settings, pairing, battery, updates and sleep.
#pragma once
#include <memory>

#include "catalog.h"
#include "game.h"

namespace rtp {

class Shell {
 public:
  enum class Mode : uint8_t { Picker, Settings, Battery, Lobby, Playing, Update, Check, Asleep };

  explicit Shell(Platform& p);
  void begin(uint32_t now, bool hardwareCheck);
  // Once per frame, about every 10 ms. raw has a bit for every heart that is down.
  void tick(uint32_t now, Mask raw);

  const Canvas& canvas() const { return c_; }
  uint16_t hz() const { return snd_.hz(); }
  int volume() const { return set_.sound; }      // 0..3
  int brightness() const { return set_.light; }  // 0..3
  bool asleep() const { return mode_ == Mode::Asleep; }
  void wake(uint32_t now);

  // Opens a game directly. Used by the tests.
  void launch(int id);
  void home();
  void openUpdate() { enter(Mode::Update); }
  Mode mode() const { return mode_; }
  Game* game() { return game_.get(); }
  Party& party() { return party_; }
  Settings& settings() { return set_; }
  int selected() const;
  int gameId() const { return def_ ? def_->id : 0; }  // the open game, 0 = none

 private:
  void enter(Mode m);
  bool combos();
  void picker();
  void settings_();
  void battery();
  void lobby();
  void play();
  void update();
  void check();
  void drawPaused();
  void rememberFriends();
  void startParty();
  int entries(int col) const;

  Platform& p_;
  Input in_;
  Canvas c_;
  Sound snd_;
  Rng rng_;
  Settings set_, gameSet_;
  Keeper keep_;
  Party party_;
  Ctx ctx_;
  std::unique_ptr<Game> game_;
  const GameDef* def_ = nullptr;
  Mode mode_ = Mode::Picker;
  uint32_t now_ = 0, last_ = 0, at_ = 0, gameNow_ = 0, bootAt_ = 0;
  int col_ = 0, idx_ = 0, page_ = 0, updating_ = 0;
  uint32_t movedAt_ = 0, readyAt_ = 0, checkAt_ = 0;
  Mask seenHearts_ = 0;
  int players_ = 0;
  bool restart_ = false, greeted_ = false;
  uint32_t doneAt_ = 0;
};

}  // namespace rtp
