// Simulated devices that share simulated air. Used by the tests.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../components/core/games/friends.h"
#include "../components/core/shell.h"

namespace sim {
using namespace rtp;

struct Link {
  int a, b;  // device numbers, a called b
  bool up = true;
};

struct Air {
  uint32_t now = 0;
  uint32_t latency = 30;
  int beaconLoss = 20;  // percent
  Rng rng{77};
  std::vector<class SimRadio*> radios;
  std::vector<Link> links;
  std::vector<std::vector<bool>> blocked;  // blocked[a][b]: out of range
  void deliverBeacons();
  void breakLinks(int dev);  // walks out of range suddenly
  bool canHear(int a, int b) const { return !blocked[a][b]; }
};

class SimRadio : public Radio {
 public:
  SimRadio(Air& air, int me) : air_(air), me_(me) {}
  void start() override { on_ = true; }
  void stop() override;
  void advertise(const uint8_t* d, uint8_t len) override { ad_.assign(d, d + len); }
  void listen(bool on) override { listening_ = on; }
  void connect(int peer) override;
  void disconnect(int conn) override;
  bool send(int conn, const uint8_t* d, uint8_t len) override;
  bool poll(RadioEvent& e) override;
  void push(RadioEvent e, uint32_t delay) {
    uint32_t at = air_.now + delay;
    if (!q_.empty() && at < q_.back().first) at = q_.back().first;  // keeps order
    q_.push_back({at, e});
  }
  bool on() const { return on_; }
  bool listening() const { return on_ && listening_; }
  const std::vector<uint8_t>& ad() const { return ad_; }

 private:
  Air& air_;
  int me_;
  bool on_ = false, listening_ = false;
  std::vector<uint8_t> ad_;
  std::deque<std::pair<uint32_t, RadioEvent>> q_;
};

inline void SimRadio::stop() {
  for (size_t i = 0; i < air_.links.size(); i++)
    if (air_.links[i].up && (air_.links[i].a == me_ || air_.links[i].b == me_)) disconnect(static_cast<int>(i));
  on_ = listening_ = false;
  ad_.clear();
  q_.clear();
}
inline void SimRadio::connect(int peer) {
  RadioEvent e;
  SimRadio* o = air_.radios[peer];
  if (!o->on() || o->ad().empty() || !air_.canHear(me_, peer) || air_.rng.chance(10)) {
    e.type = RadioEvent::ConnectFailed;
    return push(e, 400);
  }
  air_.links.push_back({me_, peer, true});
  e.type = RadioEvent::Connected;
  e.peer = static_cast<int>(air_.links.size()) - 1;
  push(e, 60);
  e.incoming = true;
  o->push(e, 60);
}
inline void SimRadio::disconnect(int conn) {
  Link& l = air_.links[conn];
  if (!l.up) return;
  l.up = false;
  RadioEvent e;
  e.type = RadioEvent::Disconnected;
  e.peer = conn;
  air_.radios[l.a == me_ ? l.b : l.a]->push(e, air_.latency);
}
inline bool SimRadio::send(int conn, const uint8_t* d, uint8_t len) {
  if (len > kMaxLen) std::printf("message too long: %d\n", len), std::abort();
  if (conn < 0 || !air_.links[conn].up) return false;
  RadioEvent e;
  e.type = RadioEvent::Data;
  e.peer = conn;
  e.len = len;
  memcpy(e.data, d, len);
  Link& l = air_.links[conn];
  air_.radios[l.a == me_ ? l.b : l.a]->push(e, air_.latency / 2 + static_cast<uint32_t>(air_.rng.below(static_cast<int>(air_.latency) + 1)));
  return true;
}
inline bool SimRadio::poll(RadioEvent& e) {
  if (q_.empty() || q_.front().first > air_.now) return false;
  e = q_.front().second;
  q_.pop_front();
  return true;
}
inline void Air::deliverBeacons() {
  for (size_t a = 0; a < radios.size(); a++) {
    if (!radios[a]->on() || radios[a]->ad().empty()) continue;
    for (size_t b = 0; b < radios.size(); b++) {
      if (a == b || !radios[b]->listening() || !canHear(a, b) || rng.chance(beaconLoss)) continue;
      RadioEvent e;
      e.type = RadioEvent::Seen;
      e.peer = static_cast<int>(a);
      e.len = static_cast<uint8_t>(radios[a]->ad().size());
      memcpy(e.data, radios[a]->ad().data(), e.len);
      radios[b]->push(e, 2);
    }
  }
}
inline void Air::breakLinks(int dev) {
  // Messages in flight are lost, and each side only notices after a while.
  for (size_t i = 0; i < links.size(); i++) {
    Link& l = links[i];
    if (!l.up || (l.a != dev && l.b != dev)) continue;
    l.up = false;
    RadioEvent e;
    e.type = RadioEvent::Disconnected;
    e.peer = static_cast<int>(i);
    radios[l.a]->push(e, 500 + rng.below(1500));
    radios[l.b]->push(e, 500 + rng.below(1500));
  }
}

class SimUpdater : public Updater {
 public:
  State s = State::Off;
  int pct = 0;
  void share() override { s = State::Waiting; }
  void get() override { s = State::Searching; }
  void stop() override { s = State::Off; }
  State state() override { return s; }
  int progress() override { return pct; }
};

class SimPlatform : public Platform {
 public:
  SimPlatform(Air& air, int n, uint32_t id) : radio_(air, n), id_(id), rng_(id * 7 + 3) {}
  uint32_t deviceId() override { return id_; }
  uint32_t random() override { return rng_.next(); }
  bool load(const char* key, void* d, size_t n) override {
    auto it = store.find(key);
    if (it == store.end() || it->second.size() != n) return false;
    memcpy(d, it->second.data(), n);
    return true;
  }
  void save(const char* key, const void* d, size_t n) override {
    saves++;
    store[key].assign(static_cast<const char*>(d), n);
  }
  Power power() override { return pw; }
  void restart() override { restarts++; }
  Radio& radio() override { return radio_; }
  Updater& updater() override { return up; }

  std::map<std::string, std::string> store;
  Power pw;
  SimUpdater up;
  int restarts = 0, saves = 0;

 private:
  SimRadio radio_;
  uint32_t id_;
  Rng rng_;
};

// Presses hearts the way a game's hint asks for.
class Bot {
 public:
  int mistakes = 0;  // percent
  uint32_t think = 120;
  Mask step(uint32_t now, const Hint& h, Rng& r) {
    if (h.live) {
      busy_ = false;
      return h.mask;
    }
    if (!busy_) {
      if (!h.mask || now < next_) return 0;
      busy_ = true;
      mask_ = r.chance(mistakes) ? static_cast<Mask>(1 + r.below(31)) : h.mask;
      taps_ = h.taps ? h.taps : 1;
      hold_ = h.holdMs;
      from_ = now;
    }
    uint32_t t = now - from_, each = hold_ + 80u;
    if (t >= each * taps_) {
      busy_ = false;
      next_ = now + think;
      return 0;
    }
    return t % each < hold_ ? mask_ : 0;
  }

 private:
  bool busy_ = false;
  Mask mask_ = 0;
  int taps_ = 1;
  uint32_t hold_ = 70, from_ = 0, next_ = 0;
};

struct Device {
  SimPlatform p;
  std::unique_ptr<Shell> s;
  Bot bot;
  Mask raw = 0;
  Device(Air& air, int n, uint32_t id) : p(air, n, id) {}
};

struct World {
  Air air;
  std::vector<std::unique_ptr<Device>> d;
  Rng rng{4242};
  explicit World(int n, uint32_t seed = 1) {
    rng.reseed(seed * 2654435761u);
    air.rng.reseed(seed + 99);
    air.now = 1000;
    air.blocked.assign(n, std::vector<bool>(n, false));
    for (int i = 0; i < n; i++) {
      d.push_back(std::make_unique<Device>(air, i, 1000 + static_cast<uint32_t>(rng.below(1000000)) * 5 + i));
      air.radios.push_back(static_cast<SimRadio*>(&d.back()->p.radio()));
    }
    for (auto& x : d) {
      x->s = std::make_unique<Shell>(x->p);
      x->s->begin(air.now, false);
    }
  }
  void step() {
    air.now += 10;
    if (air.now % 100 == 0) air.deliverBeacons();
    for (auto& x : d) x->s->tick(air.now, x->raw);
  }
  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms / 10; i++) step();
  }
  void press(int i, Mask m, uint32_t ms = 80) {
    d[i]->raw = m;
    run(ms);
    d[i]->raw = 0;
    run(60);
  }
  // Every device's bot plays one frame.
  void botStep() {
    for (auto& x : d) {
      if (x->s->mode() == Shell::Mode::Lobby) {
        Hint h;
        if (x->s->party().linked()) h.mask = bit(x->s->party().confirmHeart());
        x->raw = x->bot.step(air.now, h, rng);
      } else if (x->s->mode() == Shell::Mode::Playing && x->s->game() &&
                 x->s->party().state() != Party::State::Paused) {
        x->raw = x->bot.step(air.now, x->s->game()->hint(), rng);
      } else {
        x->raw = 0;
      }
    }
    step();
  }
};

}  // namespace sim
