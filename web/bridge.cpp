// Runs the real game code in a web page: up to five pretend devices that hear each other through
// the simulated radio the tests use. app.js draws them and passes the presses in.
#include <emscripten.h>

#include "../firmware/test/sim.h"

using namespace sim;

// clang-format off
EM_JS(void, jsSaved, (int dev, const char* key, const void* data, int len), {
  Module.onSaved(dev, UTF8ToString(key), HEAPU8.slice(data, data + len));
});
// clang-format on

namespace {

constexpr int kDevices = kMaxParty;

class WebPlatform : public SimPlatform {
 public:
  WebPlatform(Air& air, int n, uint32_t id, uint32_t seed) : SimPlatform(air, n, id), n_(n), rng_(seed) {}
  uint32_t random() override { return rng_.next(); }
  void save(const char* key, const void* d, size_t n) override {
    SimPlatform::save(key, d, n);
    jsSaved(n_, key, d, static_cast<int>(n));
  }

 private:
  int n_;
  Rng rng_;
};

// What app.js reads. Bytes only, so there is no padding to agree on.
struct View {
  uint8_t mode, selected, game, over, volume, brightness, held, party, linked, confirm, players, hzLow, hzHigh;
  uint8_t px[kStars][4];
  uint8_t settings[7];
};

struct Toy {
  WebPlatform p;
  std::unique_ptr<Shell> s;
  bool here = false, robot = false;
  Mask raw = 0, letGo = 0;
  uint32_t downAt[kHearts] = {};
  Mask autoMask = 0;  // hearts the page holds down for the player
  uint32_t autoUntil = 0;
  int restarts = 0;

  // The robot friend: sees what to press, takes a moment, presses it.
  bool thinking = false, pressing = false;
  Mask botMask = 0;
  int taps = 1;
  uint32_t actAt = 0, holdMs = 70;

  Toy(Air& air, int n, uint32_t id, uint32_t seed) : p(air, n, id, seed) {}
};

Air air;
Rng rng;
std::unique_ptr<Toy> dev[kDevices];
View view;

void boot(Toy& d) {
  d.restarts = d.p.restarts;
  d.s = std::make_unique<Shell>(d.p);
  d.s->begin(air.now, false);
}

// A perfect player's next press. Nothing when it is not the robot's place to act.
Hint wish(Toy& d) {
  Shell& s = *d.s;
  Hint h;
  if (s.mode() == Shell::Mode::Lobby) {
    if (s.party().linked() && !(s.party().readyMask() >> s.party().me() & 1)) h.mask = bit(s.party().confirmHeart());
    return h;
  }
  // The person decides when to play again.
  if (s.mode() != Shell::Mode::Playing || !s.game() || s.game()->over() || s.party().state() != Party::State::Playing) return h;
  // Mail: read it and answer once, rather than writing all the time.
  bool mail = s.gameId() == kStarMail || s.gameId() == kLetterMail;
  if (mail && static_cast<PartyGame*>(s.game())->digest() % 2 == 0) return h;
  return s.game()->hint();
}

Mask robot(Toy& d) {
  if (d.pressing) {
    uint32_t t = air.now - d.actAt, each = d.holdMs + 90;
    if (t < each * static_cast<uint32_t>(d.taps)) return t % each < d.holdMs ? d.botMask : 0;
    d.pressing = false;
  }
  Hint h = wish(d);
  if (!h.mask) {
    d.thinking = false;
    return 0;
  }
  if (!d.thinking) {
    d.thinking = true;
    d.actAt = air.now + 320 + static_cast<uint32_t>(rng.below(420));
  }
  if (static_cast<int32_t>(air.now - d.actAt) < 0) return 0;
  d.thinking = false;
  d.pressing = true;
  d.actAt = air.now;
  d.botMask = h.mask;
  // Now and then it slips, so the person has a chance.
  bool playing = d.s->mode() == Shell::Mode::Playing && d.s->gameId() != kStarMail && d.s->gameId() != kLetterMail;
  if (playing && rng.chance(3)) d.botMask = bit((firstHeart(h.mask) + 1) % d.s->settings().colorCount());
  d.taps = h.taps ? h.taps : 1;
  d.holdMs = h.holdMs;
  return d.botMask;
}

Mask hearts(Toy& d) {
  if (d.robot) return robot(d);
  // A very quick tap still lasts long enough to be seen.
  for (int h = 0; h < kHearts; h++)
    if (d.letGo & bit(h) && air.now - d.downAt[h] >= 40) d.raw &= static_cast<Mask>(~bit(h)), d.letGo &= static_cast<Mask>(~bit(h));
  if (d.autoMask && static_cast<int32_t>(air.now - d.autoUntil) >= 0) d.autoMask = 0;
  return d.raw | d.autoMask;
}

Mask shown[kDevices];

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void rtp_create(int n, uint32_t id, uint32_t seed) {
  if (air.blocked.empty()) {
    air.now = 1000;
    air.blocked.assign(kDevices, std::vector<bool>(kDevices, false));
    air.rng.reseed(seed ^ 99);
    rng.reseed(seed ^ 0x5bd1e995);
  }
  dev[n] = std::make_unique<Toy>(air, n, id, seed);
  air.radios.push_back(static_cast<SimRadio*>(&dev[n]->p.radio()));
}
// Hands back something saved on an earlier visit. Call before rtp_here.
EMSCRIPTEN_KEEPALIVE void rtp_restore(int n, const char* key, const char* data, int len) {
  dev[n]->p.store[key].assign(data, static_cast<size_t>(len));
}
EMSCRIPTEN_KEEPALIVE void rtp_here(int n, int here) {
  Toy& d = *dev[n];
  if (d.here == !!here) return;
  if (!here) d.s->home();
  d.here = here;
  d.raw = d.letGo = d.autoMask = 0;
  d.thinking = d.pressing = false;
  if (here) boot(d);
}
EMSCRIPTEN_KEEPALIVE void rtp_robot(int n, int on) {
  Toy& d = *dev[n];
  d.robot = on;
  d.raw = d.letGo = 0;
  d.thinking = d.pressing = false;
}
EMSCRIPTEN_KEEPALIVE void rtp_press(int n, int heart, int down) {
  Toy& d = *dev[n];
  if (down) {
    d.raw |= bit(heart);
    d.letGo &= static_cast<Mask>(~bit(heart));
    d.downAt[heart] = air.now;
  } else if (d.raw & bit(heart)) {
    d.letGo |= bit(heart);
  }
}
EMSCRIPTEN_KEEPALIVE void rtp_hold(int n, int mask, int ms) {
  dev[n]->autoMask = static_cast<Mask>(mask);
  dev[n]->autoUntil = air.now + static_cast<uint32_t>(ms);
}
EMSCRIPTEN_KEEPALIVE void rtp_launch(int n, int game) {
  if (dev[n]->s->asleep()) dev[n]->s->wake(air.now);
  dev[n]->s->launch(game);
}
EMSCRIPTEN_KEEPALIVE void rtp_home(int n) {
  if (dev[n]->s->asleep()) dev[n]->s->wake(air.now);
  dev[n]->s->home();
}

EMSCRIPTEN_KEEPALIVE void rtp_run(int ms) {
  for (; ms > 0; ms -= 10) {
    air.now += 10;
    if (air.now % 100 == 0) air.deliverBeacons();
    for (int i = 0; i < kDevices; i++) {
      Toy* d = dev[i].get();
      if (!d || !d->here) continue;
      Mask m = shown[i] = hearts(*d);
      if (d->s->asleep() && m) d->s->wake(air.now);
      d->s->tick(air.now, m);
      if (d->p.restarts != d->restarts) boot(*d);
    }
  }
}

EMSCRIPTEN_KEEPALIVE const View* rtp_view(int n) {
  Shell& s = *dev[n]->s;
  Settings& t = s.settings();
  view.mode = static_cast<uint8_t>(s.mode());
  view.selected = static_cast<uint8_t>(s.selected());
  view.game = static_cast<uint8_t>(s.gameId());
  view.over = s.game() && s.game()->over();
  view.volume = static_cast<uint8_t>(s.volume());
  view.brightness = static_cast<uint8_t>(s.brightness());
  view.held = shown[n];
  view.party = static_cast<uint8_t>(s.party().state());
  view.linked = s.party().linked();
  view.confirm = s.party().confirmHeart();
  view.players = static_cast<uint8_t>(s.party().count());
  view.hzLow = static_cast<uint8_t>(s.hz() & 255);
  view.hzHigh = static_cast<uint8_t>(s.hz() >> 8);
  for (int i = 0; i < kStars; i++) {
    const Color& c = s.canvas().px[i];
    view.px[i][0] = c.r, view.px[i][1] = c.g, view.px[i][2] = c.b, view.px[i][3] = c.w;
  }
  const uint8_t v[] = {t.colors, t.goal, t.speed, t.sound, t.light, t.clue, t.coop};
  memcpy(view.settings, v, sizeof v);
  return &view;
}

EMSCRIPTEN_KEEPALIVE int rtp_picker(int heart, int i) { return i < kPerHeart ? kPicker[heart][i] : 0; }
EMSCRIPTEN_KEEPALIVE const char* rtp_name(int game) {
  const GameDef* g = findGame(game);
  return g ? g->name : "";
}
EMSCRIPTEN_KEEPALIVE int rtp_players(int game) {
  const GameDef* g = findGame(game);
  return g ? g->players : 0;
}
EMSCRIPTEN_KEEPALIVE int rtp_letter(int i) { return kLetterCode[i]; }

}  // extern "C"
