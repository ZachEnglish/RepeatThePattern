// Plays every game on simulated devices. Run with no arguments, or with part of a test's name.
#include "sim.h"

using namespace sim;

static int failures = 0;
static const char* current = "";
#define CHECK(c, ...)                                         \
  do {                                                        \
    if (!(c)) {                                               \
      failures++;                                             \
      std::printf("  FAIL %s:%d %s  ", current, __LINE__, #c); \
      std::printf(__VA_ARGS__);                               \
      std::printf("\n");                                      \
    }                                                         \
  } while (0)

static bool endless(int id) {
  return id == kPaint || id == kMusicLoop || id == kSecretLetters || id == kNightLight || id == kStarSign ||
         id == kFriendsSky || id == kStarMail || id == kLetterMail;
}

// ---------------------------------------------------------------- catalog

static void testCatalog() {
  int seen[kMaxGames] = {};
  for (int c = 0; c < kHearts; c++)
    for (int i = 0, gap = 0; i < kPerHeart; i++) {
      int id = kPicker[c][i];
      if (!id) gap = 1;
      else {
        CHECK(!gap, "hole in column %d", c);
        CHECK(findGame(id), "unknown game %d", id);
        seen[id]++;
      }
    }
  for (int i = 0; i < gameCount(); i++) {
    const GameDef& g = gameAt(i);
    CHECK(seen[g.id] == 1, "%s is in the picker %d times", g.name, seen[g.id]);
    CHECK((strlen(g.preview) + 1) % (kStars + 1) == 0, "%s preview", g.name);
    for (size_t k = kStars; k < strlen(g.preview); k += kStars + 1) CHECK(g.preview[k] == ' ', "%s preview", g.name);
    for (int j = 0; j < i; j++) CHECK(gameAt(j).id != g.id, "%s id reused", g.name);
  }
  bool used[32] = {};
  for (Mask m : kLetterCode) {
    CHECK(m && !used[m] && m != kLetterDone && m != kLetterErase && m != kLetterSpace && m != kLetterHeart, "%d", m);
    used[m] = true;
  }
  for (int a = 1; a < 32; a++)
    for (int b = 1; b < a; b++)
      if (countBits(a) == 2 && countBits(b) == 2) CHECK(mixColor(a) != mixColor(b), "%d %d", a, b);
}

// ---------------------------------------------------------------- picker and settings

static void testPicker() {
  World w(1);
  Shell& s = *w.d[0]->s;
  w.run(1200);
  CHECK(s.selected() == kPicker[0][0], "%d", s.selected());
  for (int col = 1; col < kHearts; col++)
    for (int i = 0; i < kPerHeart && kPicker[col][i]; i++) {
      w.press(0, bit(col));
      CHECK(s.selected() == kPicker[col][i], "col %d entry %d", col, i);
    }
  w.press(0, bit(1));
  w.press(0, bit(1));
  w.press(0, bit(1), 700);
  CHECK(s.mode() == Shell::Mode::Playing && s.game(), "hold starts the game");
  w.press(0, 0b10001, 2200);
  CHECK(s.mode() == Shell::Mode::Picker, "red + white goes home");

  w.press(0, 0b01010, 2200);
  CHECK(s.mode() == Shell::Mode::Battery, "blue + yellow");
  w.run(5500);
  CHECK(s.mode() == Shell::Mode::Picker, "battery closes itself");

  w.press(0, 0b01110, 2200);
  CHECK(s.mode() == Shell::Mode::Settings, "settings");
  int colors = s.settings().colorCount();
  w.press(0, bit(0));
  CHECK(s.settings().colorCount() == (colors == 5 ? 2 : colors + 1), "%d", s.settings().colorCount());
  w.press(0, 0b00011);
  int clue = s.settings().clue;
  w.press(0, bit(0));
  CHECK(s.settings().clue == (clue + 1) % 3, "%d", s.settings().clue);
  w.press(0, 0b10001, 2200);
  Shell again(w.d[0]->p);
  again.begin(w.air.now, false);
  CHECK(again.settings().clue == s.settings().clue && again.settings().colors == s.settings().colors, "kept");

  w.press(0, 0b11111, 2200);
  CHECK(w.d[0]->p.restarts == 1, "restart on release");
}

static void testSleep() {
  World w(1);
  Shell& s = *w.d[0]->s;
  w.run(110000);
  CHECK(!s.asleep(), "too early");
  w.run(15000);
  CHECK(s.asleep(), "sleeps after two minutes");
  for (auto& p : s.canvas().px) CHECK(!p.lit(), "dark");
  s.wake(w.air.now);
  w.press(0, bit(2));
  CHECK(!s.asleep() && s.mode() == Shell::Mode::Picker, "wakes");
  s.launch(kNightLight);
  w.run(14 * 60000);
  CHECK(!s.asleep(), "night light stays on");
  w.run(2 * 60000);
  CHECK(s.asleep(), "then sleeps");
  s.wake(w.air.now);
  CHECK(s.mode() == Shell::Mode::Picker, "back to the picker");
  s.launch(kRepeat);
  w.run(130000);
  CHECK(s.asleep(), "sleeps in a game");
  s.wake(w.air.now);
  CHECK(s.mode() == Shell::Mode::Playing && s.game(), "game is kept");
  w.d[0]->p.pw.batteryMv = 3100;
  w.run(100);
  CHECK(s.asleep(), "empty battery");
}

static void testUpdateScreen() {
  World w(1);
  Shell& s = *w.d[0]->s;
  auto& u = w.d[0]->p.up;
  w.run(1200);
  w.press(0, 0b10101, 2200);
  CHECK(s.mode() == Shell::Mode::Update, "update screen");
  w.press(0, bit(White));
  CHECK(u.s == Updater::State::Searching, "get");
  u.s = Updater::State::Busy;
  u.pct = 50;
  w.run(200000);
  CHECK(!s.asleep() && s.mode() == Shell::Mode::Update, "stays awake");
  u.s = Updater::State::Done;
  w.run(2500);
  CHECK(w.d[0]->p.restarts > 0, "restarts into the new version");
  u.s = Updater::State::Failed;
  w.run(9000);
  CHECK(s.mode() == Shell::Mode::Picker && u.s == Updater::State::Off, "gives up");
}

static void testHardwareCheck() {
  World w(1);
  Shell s(w.d[0]->p);
  s.begin(w.air.now, true);
  uint32_t now = w.air.now;
  auto run = [&](int ms, Mask m) {
    for (int i = 0; i < ms / 10; i++) s.tick(now += 10, m);
  };
  run(6100, 0);
  for (int h = 0; h < kHearts; h++) run(100, bit(h)), run(500, 0);
  CHECK(s.mode() == Shell::Mode::Picker, "done after all five hearts");
}

// ---------------------------------------------------------------- presses

static void testTaps() {
  auto read = [](std::vector<std::pair<Mask, int>> script) {
    Input in;
    TapReader t;
    std::string out;
    uint32_t now = 1000;
    script.push_back({0, 600});
    for (auto& s : script)
      for (int i = 0; i < s.second; i += 10) {
        in.update(now += 10, s.first);
        t.update(now, in);
        TapReader::Result r;
        while (t.next(r)) out += "tdh"[r.kind], out += static_cast<char>('0' + r.heart);
      }
    return out;
  };
  auto is = [&](const char* want, std::vector<std::pair<Mask, int>> s) {
    std::string got = read(s);
    CHECK(got == want, "wanted %s, got %s", want, got.c_str());
  };
  is("t0", {{1, 80}});
  is("d0", {{1, 80}, {0, 100}, {1, 80}});
  is("h0", {{1, 600}});
  is("t0t1", {{1, 80}, {0, 60}, {2, 80}});
  is("t0t1", {{1, 80}, {3, 60}, {2, 80}});
  is("t0t0", {{1, 80}, {0, 500}, {1, 80}});
  is("h0d2", {{1, 600}, {0, 50}, {4, 80}, {0, 90}, {4, 80}});

  Input in;
  uint32_t now = 1000;
  Mask chord = 0;
  int downs = 0;
  // A bouncy, slightly uneven two-heart press is one combination.
  for (Mask m : {1, 0, 1, 1, 3, 1, 3, 3, 3, 3, 3, 2, 3, 2, 2, 2, 0, 2, 0, 0, 0, 0, 0}) {
    in.update(now += 5, m);
    chord |= in.chord();
    downs += countBits(in.down());
  }
  for (int i = 0; i < 10; i++) in.update(now += 5, 0), chord |= in.chord();
  CHECK(chord == 3 && downs == 2, "chord %d downs %d", chord, downs);
}

// ---------------------------------------------------------------- solo games

static void testSolo() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    if (d.players > 1) continue;
    for (int setup = 0; setup < 4; setup++) {
      World w(1, 10 + setup);
      Shell& s = *w.d[0]->s;
      Settings& t = s.settings();
      t.colors = setup;
      t.goal = setup;
      t.speed = setup;
      t.clue = setup % 3;
      w.run(1000);
      s.launch(d.id);
      int limit = 60 * 60 * 100, frames = 0;
      if (endless(d.id)) {
        for (; frames < 60 * 100; frames++) w.botStep();
        CHECK(s.mode() == Shell::Mode::Playing, "%s", d.name);
        continue;
      }
      while (frames++ < limit && !(s.game() && s.game()->over())) w.botStep();
      CHECK(s.game() && s.game()->over(), "%s never finished (setup %d)", d.name, setup);
      int best = 0;
      if (w.d[0]->p.store.count("scores")) best = static_cast<uint8_t>(w.d[0]->p.store["scores"][d.id]);
      bool scored = d.id != kFourInARow && d.id != kPassItOn;
      if (scored) CHECK(best > 0, "%s has no score (setup %d)", d.name, setup);
      if (d.id == kRepeat || d.id == kBackwards || d.id == kEarsOnly || d.id == kHeartChords || d.id == kTapAndHold)
        CHECK(best == t.goalSteps(), "%s perfect play reached %d of %d", d.name, best, t.goalSteps());
      std::printf("  %-20s setup %d  %3d s  best %d\n", d.name, setup, frames / 100, best);
      // And it can be played again.
      for (int i = 0; i < 1000 && s.game()->over(); i++) w.botStep();
      CHECK(!s.game()->over(), "%s does not restart", d.name);
    }
  }
}

// A player who only gets things wrong must reach the end too, gently.
static void testLosing() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    if (d.players > 1 || endless(d.id) || d.id == kMemoryMatch) continue;
    World w(1, 5);
    Shell& s = *w.d[0]->s;
    w.run(1000);
    s.launch(d.id);
    w.d[0]->bot.mistakes = 60;
    int frames = 0;
    while (frames++ < 60 * 60 * 100 && !s.game()->over()) w.botStep();
    CHECK(s.game()->over(), "%s never ends for a clumsy player", d.name);
  }
}

// ---------------------------------------------------------------- party games

static bool allPlaying(World& w) {
  for (auto& x : w.d)
    if (x->s->mode() != Shell::Mode::Playing) return false;
  return true;
}
static bool allOver(World& w) {
  for (auto& x : w.d)
    if (!x->s->game() || !x->s->game()->over()) return false;
  return true;
}
static uint32_t digest(World& w, size_t i) { return static_cast<PartyGame*>(w.d[i]->s->game())->digest(); }

// After a quiet moment every device must agree.
static void checkSame(World& w, const char* name) {
  for (auto& x : w.d) x->raw = 0;
  w.run(3000);
  for (size_t i = 1; i < w.d.size(); i++)
    if (w.d[i]->s->game() && w.d[0]->s->game())
      CHECK(digest(w, i) == digest(w, 0), "%s: device %zu disagrees %u %u", name, i, digest(w, i), digest(w, 0));
}

static bool gather(World& w, int id, int maxMs = 40000) {
  w.run(1000);
  for (auto& x : w.d) {
    x->s->launch(id);
    for (int i = 0; i < 30; i++) w.botStep();  // people do not start at the same instant
  }
  for (int i = 0; i < maxMs / 10 && !allPlaying(w); i++) w.botStep();
  if (!allPlaying(w)) return false;
  for (auto& x : w.d)
    if (x->s->party().count() != static_cast<int>(w.d.size())) return false;
  return true;
}

static void testParty() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    if (d.players < 2) continue;
    for (int n = 2; n <= d.players; n++)
      for (int seed = 1; seed <= 3; seed++) {
        World w(n, seed * 17 + n);
        for (auto& x : w.d) x->s->settings().coop = seed % 3, x->bot.think = 100 + 60 * seed, x->bot.mistakes = seed == 3 ? 12 : 0;
        CHECK(gather(w, d.id), "%s with %d never started", d.name, n);
        if (!allPlaying(w)) continue;
        int frames = 0;
        if (endless(d.id)) {
          for (; frames < 6000; frames++) w.botStep();
          CHECK(digest(w, 0) >= 2, "%s: only %u sent", d.name, digest(w, 0));
          continue;
        }
        while (frames++ < 60 * 60 * 100 && !allOver(w)) w.botStep();
        CHECK(allOver(w), "%s with %d never finished", d.name, n);
        checkSame(w, d.name);
        if (seed == 1) std::printf("  %-26s %d devices  %3d s\n", d.name, n, frames / 100);
        for (int i = 0; i < 1500 && w.d[0]->s->game()->over(); i++) w.botStep();
        w.run(200);
        for (auto& x : w.d) CHECK(!x->s->game()->over(), "%s does not restart", d.name);
        checkSame(w, d.name);
      }
  }
}

// Many devices opening the same game in every order must end up in one party.
static void testGather() {
  for (int seed = 1; seed <= 40; seed++) {
    int n = 2 + seed % 4;
    World w(n, seed);
    w.air.beaconLoss = seed % 3 * 30;
    bool ok = gather(w, kPassItAlong, 60000);
    int count = w.d[0]->s->party().count();
    // Someone may arrive after the others began; that is allowed only if a party did start.
    CHECK(ok, "seed %d: %d of %d together", seed, count, n);
  }
  // Two pairs in one room, a two-player game: two separate parties.
  for (int seed = 1; seed <= 20; seed++) {
    World w(4, seed);
    for (auto& x : w.d) x->s->launch(kRace);
    for (int i = 0; i < 4000 && !allPlaying(w); i++) w.botStep();
    CHECK(allPlaying(w), "seed %d: two pairs", seed);
    for (auto& x : w.d) CHECK(x->s->party().count() == 2, "pairs of %d", x->s->party().count());
  }
  // Different games never mix.
  World w(2, 3);
  w.d[0]->s->launch(kRace);
  w.d[1]->s->launch(kStarToss);
  for (int i = 0; i < 1500; i++) w.botStep();
  for (auto& x : w.d) CHECK(!x->s->party().linked(), "mixed games");
}

// Someone walks out of range and comes back. Nothing may be lost or done twice.
static void testDropouts() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    if (d.players < 2 || endless(d.id)) continue;
    for (int seed = 1; seed <= 6; seed++) {
      int n = d.players == 2 ? 2 : 2 + seed % 4;
      World w(n, seed * 5);
      if (!gather(w, d.id)) {
        CHECK(false, "%s never started", d.name);
        continue;
      }
      for (int round = 0; round < 4 && !allOver(w); round++) {
        for (int i = 0; i < 300 + w.rng.below(900) && !allOver(w); i++) w.botStep();
        int who = w.rng.below(n);
        for (int o = 0; o < n; o++) w.air.blocked[who][o] = w.air.blocked[o][who] = true;
        w.air.breakLinks(who);
        for (int i = 0; i < 400; i++) w.botStep();
        for (int o = 0; o < n; o++) w.air.blocked[who][o] = w.air.blocked[o][who] = false;
        for (int i = 0; i < 1000; i++) w.botStep();
        for (auto& x : w.d)
          CHECK(x->s->party().state() == Party::State::Playing, "%s seed %d: did not come back (state %d)", d.name, seed,
                static_cast<int>(x->s->party().state()));
        if (failures > 20) return;
      }
      checkSame(w, d.name);
    }
  }
}

// Someone leaves for good.
static void testLeaving() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    if (d.players < 2) continue;
    for (int how = 0; how < 2; how++)
      for (int seed = 1; seed <= 4; seed++) {
        int n = d.players == 2 ? 2 : 3 + seed % 3;
        World w(n, seed * 3 + how);
        if (!gather(w, d.id)) {
          CHECK(false, "%s never started", d.name);
          continue;
        }
        for (int i = 0; i < 1500; i++) w.botStep();
        int who = 0;
        for (int i = 0; i < n; i++)
          if (!w.d[i]->s->party().leading()) who = i;
        if (how == 0) {
          w.d[who]->s->home();  // chose to leave
        } else {
          for (int o = 0; o < n; o++) w.air.blocked[who][o] = w.air.blocked[o][who] = true;
          w.air.breakLinks(who);
        }
        for (int i = 0; i < 2600; i++) w.botStep();
        for (int i = 0; i < n; i++) {
          bool playing = w.d[i]->s->mode() == Shell::Mode::Playing;
          CHECK(playing == (n > 2 && i != who), "%s: device %d of %d, left %d, how %d, mode %d state %d", d.name, i, n, who, how,
                static_cast<int>(w.d[i]->s->mode()), static_cast<int>(w.d[i]->s->party().state()));
        }
        if (n == 2) continue;
        // The rest can finish.
        auto over = [&] {
          for (int i = 0; i < n; i++)
            if (i != who && !(w.d[i]->s->game() && w.d[i]->s->game()->over())) return false;
          return true;
        };
        int frames = 0;
        while (frames++ < 60 * 60 * 100 && !over()) w.botStep();
        CHECK(over(), "%s: the others never finished", d.name);
      }
  }
}

static void testFriends() {
  World w(3, 8);
  CHECK(gather(w, kHotStar), "start");
  for (auto& x : w.d) {
    FriendBook b;
    CHECK(x->p.load("friends", &b, sizeof b), "saved");
    int n = 0;
    for (auto& f : b.f) n += f.id != 0;
    CHECK(n == 2, "%d friends", n);
  }
}

static void testMail() {
  World w(2, 2);
  CHECK(gather(w, kLetterMail), "start");
  auto type = [&](int i, const char* s) {
    for (; *s; s++) w.press(i, kLetterCode[*s - 'A']);
    w.press(i, kLetterDone);
  };
  w.run(500);
  type(0, "ABCDEFGHIJKLMNOP");
  w.run(2500);
  // The friend's board shows each letter in turn.
  std::string got;
  for (int k = 0; k < 16; k++) {
    Mask m = 0;
    for (int c = 0; c < kHearts; c++)
      if (w.d[1]->s->canvas().px[star(1, c)].lit()) m |= bit(c);
    got += letterOf(m) ? letterOf(m) : '?';
    w.press(1, bit(0));
  }
  CHECK(got == "ABCDEFGHIJKLMNOP", "%s", got.c_str());
}

// Random hearts in every game. Built with the address and undefined-behavior checkers.
static void testMash() {
  for (int g = 0; g < gameCount(); g++) {
    const GameDef& d = gameAt(g);
    int n = d.players == 1 ? 1 : d.players == 2 ? 2 : 4;
    for (int seed = 1; seed <= 3; seed++) {
      World w(n, seed * 31);
      if (n == 1) w.run(1000), w.d[0]->s->launch(d.id);
      else if (!gather(w, d.id)) CHECK(false, "%s never started", d.name);
      for (int i = 0; i < 60 * 300; i++) {
        for (auto& x : w.d)
          if (w.rng.chance(6)) {
            x->raw = w.rng.chance(50) ? 0 : static_cast<Mask>(w.rng.chance(70) ? bit(w.rng.below(5)) : w.rng.below(32));
            // Leaving on purpose is tested elsewhere.
          }
        if (n > 1 && w.rng.below(3000) == 0) w.air.breakLinks(w.rng.below(n));
        w.step();
      }
      if (n > 1 && allPlaying(w) && !endless(d.id)) {  // unread mail legitimately waits
        for (auto& x : w.d) x->raw = 0;
        w.run(12000);
        checkSame(w, d.name);
      }
    }
  }
}

int main(int argc, char** argv) {
  struct {
    const char* name;
    void (*fn)();
  } tests[] = {{"catalog", testCatalog},   {"taps", testTaps},       {"picker", testPicker},
               {"sleep", testSleep},       {"update", testUpdateScreen}, {"check", testHardwareCheck},
               {"solo", testSolo},         {"losing", testLosing},   {"gather", testGather},
               {"party", testParty},       {"friends", testFriends}, {"mail", testMail},
               {"dropouts", testDropouts}, {"leaving", testLeaving}, {"mash", testMash}};
  for (auto& t : tests) {
    if (argc > 1 && !strstr(t.name, argv[1])) continue;
    current = t.name;
    int before = failures;
    std::printf("%s\n", t.name);
    t.fn();
    std::printf("%s %s\n", failures == before ? "ok  " : "BAD ", t.name);
    std::fflush(stdout);
  }
  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  return failures ? 1 : 0;
}
