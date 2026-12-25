#include "shell.h"

#include <cstring>

namespace rtp {
namespace {

constexpr uint32_t kComboMs = 2000;
constexpr uint32_t kStartMs = 600;
constexpr uint32_t kIdleMs = 120000, kPartyIdleMs = 300000, kFadeMs = 5000;
constexpr uint16_t kLowMv = 3450, kEmptyMv = 3200;

constexpr Mask kHome = 0b10001;      // red + white
constexpr Mask kBattery = 0b01010;   // blue + yellow
constexpr Mask kSettings = 0b01110;  // blue + green + yellow
constexpr Mask kUpdate = 0b10101;    // red + green + white

Color previewColor(char ch) {
  switch (ch) {
    case 'r': return heartColor(Red);
    case 'b': return heartColor(Blue);
    case 'g': return heartColor(Green);
    case 'y': return heartColor(Yellow);
    case 'w': return heartColor(White);
    case 'p': return kPurple;
    case 'k': return kPink;
    case 'o': return kGold;
    default: return kOff;
  }
}

int batteryRows(uint16_t mv) { return mv > 3950 ? 4 : mv > 3780 ? 3 : mv > 3600 ? 2 : 1; }

}  // namespace

Shell::Shell(Platform& p) : p_(p), keep_(p), party_(p.radio()), ctx_{0, in_, c_, snd_, rng_, gameSet_, keep_, party_} {}

void Shell::begin(uint32_t now, bool hardwareCheck) {
  now_ = last_ = at_ = bootAt_ = now;
  rng_.reseed(p_.random());
  if (!p_.load("settings", &set_, sizeof set_) || set_.version != 1) set_ = Settings();
  set_.clean();
  keep_.begin();
  StarSign s;
  if (!p_.load("sign", &s, sizeof s)) {
    // Until its owner chooses, each device gets a star sign of its own.
    uint32_t id = p_.deviceId();
    int a = static_cast<int>(id % kHearts), b = (a + 1 + static_cast<int>(id / 7 % (kHearts - 1))) % kHearts;
    s.color = bit(a) | bit(b);
    s.tune = static_cast<uint8_t>(id / 31 % kSignTunes);
    p_.save("sign", &s, sizeof s);
  }
  in_.touch(now);
  mode_ = Mode::Picker;
  if (hardwareCheck) enter(Mode::Check);
}

void Shell::enter(Mode m) {
  if (mode_ == Mode::Update && m != Mode::Update) p_.updater().stop();
  if (m != Mode::Lobby && m != Mode::Playing) {
    party_.close();
    game_.reset();
    def_ = nullptr;
  }
  mode_ = m;
  at_ = now_;
  movedAt_ = now_;
  page_ = 0;
  updating_ = 0;
  doneAt_ = 0;
  seenHearts_ = 0;
  in_.touch(now_);
  in_.swallow();
}

void Shell::home() {
  snd_.stop();
  enter(Mode::Picker);
}

int Shell::selected() const { return kPicker[col_][idx_]; }

int Shell::entries(int col) const {
  int n = 0;
  while (n < kPerHeart && kPicker[col][n]) n++;
  return n;
}

void Shell::launch(int id) {
  const GameDef* d = findGame(id);
  if (!d) return;
  enter(Mode::Lobby);
  def_ = d;
  ctx_.id = id;
  if (d->players > 1) {
    PartyConfig cfg;
    cfg.game = d->id;
    cfg.rules = d->rules;
    cfg.max = d->players;
    cfg.options = set_.pack();
    StarSign s;
    p_.load("sign", &s, sizeof s);
    party_.open(cfg, p_.deviceId(), s, p_.random());
    players_ = 1;
    return;
  }
  gameSet_ = set_;
  game_ = d->make();
  gameNow_ += 1000;
  ctx_.now = gameNow_;
  game_->begin(ctx_);
  mode_ = Mode::Playing;
}

void Shell::startParty() {
  rememberFriends();
  gameSet_ = Settings::unpack(party_.options());
  gameSet_.sound = set_.sound;
  gameSet_.light = set_.light;
  game_ = def_->make();
  gameNow_ += 1000;
  ctx_.now = gameNow_;
  game_->begin(ctx_);
  mode_ = Mode::Playing;
  in_.swallow();
}

void Shell::rememberFriends() {
  FriendBook b;
  if (!p_.load("friends", &b, sizeof b)) b = FriendBook();
  bool changed = false;
  for (int i = 0; i < party_.count(); i++) {
    if (i == party_.me()) continue;
    const Player& pl = party_.player(i);
    Friend* slot = nullptr;
    for (auto& f : b.f)
      if (f.id == pl.id) slot = &f;
    if (!slot) {
      // A new friend takes a random free star. With a full sky the first one gives way.
      int from = rng_.below(kStars);
      for (int k = 0; k < kStars && !slot; k++)
        if (!b.f[(from + k) % kStars].id) slot = &b.f[(from + k) % kStars];
      if (!slot) slot = &b.f[0];
    }
    if (slot->id == pl.id && slot->color == pl.sign.color && slot->tune == pl.sign.tune) continue;
    slot->id = pl.id;
    slot->color = pl.sign.color;
    slot->tune = pl.sign.tune;
    changed = true;
  }
  if (changed) p_.save("friends", &b, sizeof b);
}

// Hearts held together for two seconds. Returns true if one fired.
bool Shell::combos() {
  if (in_.held() == kAllHearts && in_.steadyMs() > kComboMs) restart_ = true;
  if (restart_) {
    c_.fill(dim(heartColor(White), 60));
    if (!in_.held()) {
      restart_ = false;
      party_.close();
      p_.restart();
    }
    return true;
  }
  if (in_.steadyMs() < kComboMs) return false;
  Mask h = in_.held();
  if (h == kHome) {
    snd_.tone(1319, 60);
    enter(Mode::Picker);
    return true;
  }
  if (h == kSettings && mode_ == Mode::Settings) return enter(Mode::Picker), true;
  // The rest only work in the picker, where holding hearts cannot be part of a game.
  if (mode_ != Mode::Picker) return false;
  if (h == kBattery) return enter(Mode::Battery), true;
  if (h == kSettings) return enter(Mode::Settings), true;
  if (h == kUpdate) return enter(Mode::Update), true;
  return false;
}

void Shell::wake(uint32_t now) {
  if (mode_ != Mode::Asleep) return;
  now_ = last_ = now;
  in_.touch(now);
  // A solo game carries on where it stopped.
  mode_ = game_ && def_ && def_->players == 1 && !game_->wantsSleep() ? Mode::Playing : Mode::Picker;
  if (mode_ == Mode::Picker) enter(Mode::Picker);
  at_ = now;
  in_.swallow();
}

void Shell::tick(uint32_t now, Mask raw) {
  uint32_t dt = now - last_;
  if (dt > 100) dt = 100;  // never let a hiccup skip part of a game
  last_ = now;
  now_ = now;
  if (mode_ == Mode::Asleep) {
    c_.clear();
    return;
  }
  in_.update(now, raw);
  party_.tick(now);
  if (!combos()) {
    if (mode_ == Mode::Playing) gameNow_ += party_.state() == Party::State::Paused ? 0 : dt;
    switch (mode_) {
      case Mode::Picker: picker(); break;
      case Mode::Settings: settings_(); break;
      case Mode::Battery: battery(); break;
      case Mode::Lobby: lobby(); break;
      case Mode::Playing: play(); break;
      case Mode::Update: update(); break;
      case Mode::Check: check(); break;
      case Mode::Asleep: break;
    }
  }
  snd_.update(now);

  // Sleep
  if (mode_ == Mode::Asleep) return;
  Power pw = p_.power();
  if (!pw.usb && pw.batteryMv < kLowMv && now % 4000 < 120) c_.set(3, 0, heartColor(Red));
  bool empty = !pw.usb && pw.batteryMv < kEmptyMv && now - bootAt_ > 5000;
  bool stay = mode_ == Mode::Update || mode_ == Mode::Check || (mode_ == Mode::Playing && game_ && game_->keepAwake());
  uint32_t limit = party_.state() == Party::State::Off ? kIdleMs : kPartyIdleMs;
  uint32_t idle = stay || in_.held() ? 0 : now - in_.lastActivity();
  bool wants = mode_ == Mode::Playing && game_ && game_->wantsSleep();
  if (idle >= limit || empty || wants) {
    party_.close();
    snd_.stop();
    if (def_ && def_->players > 1) game_.reset();
    p_.updater().stop();
    c_.clear();
    mode_ = Mode::Asleep;
  } else if (idle > limit - kFadeMs) {
    c_.scale(static_cast<int>((limit - idle) * 255 / kFadeMs));
  }
}

// ---------------------------------------------------------------- Picker

void Shell::picker() {
  c_.clear();
  if (now_ - bootAt_ < 900) {  // hello
    int k = static_cast<int>((now_ - bootAt_) / 90);
    for (int i = 0; i < kStars; i++)
      if (i / kHearts + i % kHearts <= k) c_.set(i, dim(heartColor(i % kHearts), 160));
    if (!greeted_) greeted_ = true, snd_.signTune(0);
    return;
  }

  // Letting go of a heart moves; holding one starts the game.
  Mask tap = in_.chord();
  if (tap && countBits(tap) == 1 && in_.chordMs() < kStartMs) {
    int h = firstHeart(tap);
    if (h == col_) idx_ = (idx_ + 1) % entries(col_);
    else col_ = h, idx_ = 0;
    movedAt_ = now_;
    snd_.tone(static_cast<uint16_t>(heartHz(col_) + (idx_ % kRows) * 60), 50);
  }
  Mask held = in_.held();
  if (countBits(held) == 1 && in_.unionSoFar() == held && in_.steadyMs() >= kStartMs) {
    int h = firstHeart(held);
    if (h != col_) col_ = h, idx_ = 0;
    snd_.good();
    launch(kPicker[col_][idx_]);
    return;
  }

  // After a moment, a little film of the game plays now and then.
  uint32_t still = now_ - movedAt_;
  const GameDef* d = findGame(selected());
  if (still > 900 && d && !held) {
    int frames = static_cast<int>((strlen(d->preview) + 1) / (kStars + 1));
    uint32_t film = static_cast<uint32_t>(frames) * 2 * 380, cyc = (still - 900) % (film + 1800);
    if (cyc < film) {
      const char* f = d->preview + (cyc / 380 % static_cast<uint32_t>(frames)) * (kStars + 1);
      for (int i = 0; i < kStars; i++) c_.set(i, dim(previewColor(f[i]), 200));
      return;
    }
  }
  for (int c = 0; c < kHearts; c++) {
    int n = entries(c), page = c == col_ ? idx_ / kRows : 0;
    for (int r = 0; r < kRows && page * kRows + r < n; r++) {
      Color col = heartColor(c);
      // The second set of four is pale, or gold for white.
      if (page) col = c == White ? kGold : mixColor(static_cast<Mask>(bit(c) | bit(White)));
      bool here = c == col_ && r == idx_ % kRows;
      int lv = here ? pulse(now_ - movedAt_, 700, 90, 255) : c == col_ ? 40 : 22;
      if (here && held == bit(c)) lv = 90 + static_cast<int>(in_.steadyMs() * 165 / kStartMs);
      c_.set(r, c, dim(col, lv));
    }
  }
}

// ---------------------------------------------------------------- Settings

void Shell::settings_() {
  c_.clear();
  uint8_t* v[2][kHearts] = {{&set_.colors, &set_.goal, &set_.speed, &set_.sound, &set_.light},
                            {&set_.clue, &set_.coop, nullptr, nullptr, nullptr}};
  Mask m = in_.chord();
  if (countBits(m) == 1) {
    int h = firstHeart(m);
    if (uint8_t* p = v[page_][h]) {
      *p = static_cast<uint8_t>((*p + 1) % (page_ ? 3 : 4));
      p_.save("settings", &set_, sizeof set_);
      snd_.heart(h, 120);
    }
  } else if (countBits(m) == 2) {
    page_ ^= 1;
    snd_.tone(1319, 50);
  }
  for (int c = 0; c < kHearts; c++) {
    if (!v[page_][c]) continue;
    int steps = page_ ? 3 : 4;
    for (int i = 0; i < steps; i++)
      c_.set(3 - i, c, i <= *v[page_][c] ? dim(heartColor(c), 200) : dim(kSoftWhite, 40));
  }
}

void Shell::battery() {
  Power pw = p_.power();
  int rows = batteryRows(pw.batteryMv);
  c_.clear();
  uint32_t t = now_ - at_;
  for (int r = 0; r < rows && t > static_cast<uint32_t>(r) * 150; r++)
    c_.row(3 - r, dim(heartColor(rows == 1 ? Red : rows == 2 ? Yellow : Green), 140));
  if (pw.usb) c_.row(rows < 4 ? 3 - rows : 0, dim(kGold, pulse(now_, 1200, 0, 120)));  // charging
  if (t > 5000 || in_.chord()) home();
}

// ---------------------------------------------------------------- Pairing

void Shell::lobby() {
  c_.clear();
  if (party_.state() == Party::State::Playing) return startParty();
  if (!def_) return home();
  int n = party_.count(), me = party_.me();
  if (n != players_) {
    if (n > players_) snd_.signTune(party_.player(n > 1 && me == n - 1 ? 0 : n - 1).sign.tune % kSignTunes);
    players_ = n;
  }
  if (!party_.linked()) {
    // Looking for friends: a ring spreads out in my star sign's color.
    StarSign s = party_.player(0).sign;
    int k = static_cast<int>((now_ - at_) / 170 % 8);
    for (int i = 0; i < kStars; i++) {
      int r = i / kHearts, c = i % kHearts;
      int d = (r > 1 ? r - 2 : 1 - r) + (c > 2 ? c - 2 : 2 - c);
      if (d == k) c_.set(i, dim(mixColor(s.color), 170));
    }
    return;
  }
  Mask down = in_.down();
  if (def_->players == 2) {
    // Both boards show the same color. Each player presses that heart to say "yes, us two".
    int h = party_.confirmHeart();
    c_.fill(dim(heartColor(h), pulse(now_, 1100, 30, 130)));
    if (party_.readyMask() >> me & 1) c_.row(3, heartColor(h));
    if (party_.readyMask() >> (1 - me) & 1) c_.row(0, heartColor(h));
    if (down & bit(h)) party_.setReady();
    return;
  }
  // One column for each friend in their star sign. Any heart means "I'm ready".
  for (int i = 0; i < n; i++) {
    Color c = mixColor(party_.player(i).sign.color);
    bool ok = party_.readyMask() >> i & 1;
    for (int r = 0; r < kRows; r++)
      if (r >= 2 || ok) c_.set(r, i, dim(c, ok ? 220 : i == me ? pulse(now_, 800, 40, 220) : 80));
  }
  for (int i = n; i < def_->players; i++) c_.set(3, i, dim(kSoftWhite, pulse(now_ + i * 200, 1600, 5, 60)));
  if (down) party_.setReady();
}

void Shell::drawPaused() {
  // Two bars, like a pause button, breathing while the other device is looked for.
  c_.clear();
  Color c = dim(heartColor(Blue), pulse(now_, 1500, 20, 150));
  for (int r = 0; r < kRows; r++) c_.set(r, 1, c), c_.set(r, 3, c);
}

void Shell::play() {
  if (!game_) return home();
  if (def_->players > 1) {
    if (party_.state() == Party::State::Paused) return drawPaused();
    if (party_.state() == Party::State::Ended) {
      if (!game_->over()) snd_.lose();
      enter(Mode::Picker);
      col_ = Red;  // offer the game that needs no friend
      idx_ = 0;
      return;
    }
  }
  ctx_.now = gameNow_;
  game_->tick(ctx_);
}

// ---------------------------------------------------------------- Updates

void Shell::update() {
  c_.clear();
  Updater& u = p_.updater();
  if (!updating_) {
    // Red side: arrow up, share from here. White side: arrow down, get one from a friend.
    int k = static_cast<int>(now_ / 200 % 4);
    Color a = dim(heartColor(Red), 60), b = dim(heartColor(White), 60);
    for (int r = 0; r < kRows; r++) {
      c_.set(r, 0, a), c_.set(r, 1, a), c_.set(r, 3, b), c_.set(r, 4, b);
    }
    c_.set(3 - k, 0, heartColor(Red)), c_.set(3 - k, 1, heartColor(Red));
    c_.set(k, 3, heartColor(White)), c_.set(k, 4, heartColor(White));
    Mask m = in_.chord();
    if (m == bit(Red)) updating_ = 1, u.share(), snd_.good();
    if (m == bit(White)) updating_ = 2, u.get(), snd_.good();
    if (now_ - at_ > 60000) home();
    return;
  }
  Color tint = updating_ == 1 ? heartColor(Red) : heartColor(White);
  switch (u.state()) {
    case Updater::State::Busy: {
      int lit = u.progress() * kStars / 100;
      for (int i = 0; i < kStars; i++) c_.set(star(kRows - 1 - i / kHearts, i % kHearts), i < lit ? dim(kGold, 200) : kOff);
      int i = lit < kStars ? lit : kStars - 1;
      c_.set(star(kRows - 1 - i / kHearts, i % kHearts), dim(kGold, pulse(now_, 500, 20, 255)));
      doneAt_ = 0;
      break;
    }
    case Updater::State::Checking: c_.fill(dim(kGold, pulse(now_, 400, 40, 160))); break;
    case Updater::State::Done:
      if (!doneAt_) doneAt_ = now_, snd_.win();
      c_.fill(dim(heartColor(Green), 150));
      if (now_ - doneAt_ > 2000) p_.restart();
      break;
    case Updater::State::UpToDate:
      if (!doneAt_) doneAt_ = now_, snd_.good();
      c_.fill(dim(heartColor(Blue), 110));
      if (in_.chord() || now_ - doneAt_ > 8000) home();
      break;
    case Updater::State::LowBattery:
    case Updater::State::Failed:
      if (!doneAt_) doneAt_ = now_, snd_.miss();
      c_.clear();
      if (u.state() == Updater::State::LowBattery) c_.row(3, dim(heartColor(Red), pulse(now_, 700, 20, 200)));
      else c_.fill(dim(heartColor(Red), 60));
      if (in_.chord() || now_ - doneAt_ > 8000) home();
      break;
    default: {  // waiting or searching
      int k = static_cast<int>(now_ / 220 % 5);
      for (int r = 0; r < kRows; r++) {
        int row = updating_ == 1 ? 3 - r : r;
        if (k == r) c_.row(row, dim(tint, 160));
      }
      // Nobody came: do not leave the radio on all night.
      if (now_ - at_ > 600000) home();
    }
  }
}

// ---------------------------------------------------------------- Hardware check

// Started by holding the middle heart while switching on. Every light shows red, green, blue and
// white in turn; every heart lights its column and plays its note.
void Shell::check() {
  c_.clear();
  uint32_t t = now_ - at_;
  static constexpr Color kPure[] = {{255, 0, 0, 0}, {0, 255, 0, 0}, {0, 0, 255, 0}, {0, 0, 0, 255}};
  if (t < 4000) {
    c_.fill(dim(kPure[t / 1000], 90));
  } else if (t < 6000) {
    c_.set(static_cast<int>((t - 4000) / 100), heartColor(White));  // the order of the lights
  } else {
    Power pw = p_.power();
    for (int r = 0; r < batteryRows(pw.batteryMv); r++) c_.set(3 - r, 2, dim(pw.usb ? kGold : heartColor(Green), 40));
    Mask d = in_.down();
    if (d) snd_.heart(firstHeart(d), 300);
    seenHearts_ |= d;
    for (int h = 0; h < kHearts; h++) {
      if (seenHearts_ & bit(h)) c_.set(0, h, dim(heartColor(h), 60));
      if (in_.held() & bit(h)) c_.column(h, heartColor(h));
    }
    if (seenHearts_ == kAllHearts && !in_.held() && !snd_.busy()) {
      snd_.win();
      home();
    }
  }
}

}  // namespace rtp
