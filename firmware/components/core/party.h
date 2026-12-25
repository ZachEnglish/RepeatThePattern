// A party is two to five devices playing one game together.
//
// One device leads. Every move goes to the leader, which numbers it and sends it to everyone, so
// all devices see the same moves in the same order. A game that only changes its shared state when
// a move arrives through next() therefore stays identical on every device.
//
// If someone drops out, the game pauses for everyone. The leader keeps the recent moves and
// replays what was missed when they return.
#pragma once
#include <deque>

#include "platform.h"
#include "types.h"

namespace rtp {

constexpr int kMaxParty = 5;
// Bump when messages below change shape. Devices with different numbers ignore each other.
constexpr uint8_t kPartyProtocol = 1;

struct StarSign {
  Mask color = 0x03;  // two hearts, mixed
  uint8_t tune = 0;
  bool operator==(const StarSign& o) const { return color == o.color && tune == o.tune; }
};

struct Player {
  uint32_t id = 0;
  StarSign sign;
};

struct PartyEvent {
  static constexpr int kMaxData = 14;
  static constexpr uint8_t kLeft = 0;  // sent by the party itself: player `from` is gone
  uint8_t from = 0;
  uint8_t type = 0;
  uint8_t len = 0;
  uint8_t data[kMaxData] = {};
};

struct PartyConfig {
  uint8_t game = 0;   // stable game number
  uint8_t rules = 1;  // bump when a game's own events change meaning
  uint8_t min = 2, max = 2;
  uint32_t options = 0;  // the leader's settings, handed to everyone at the start
};

class Party {
 public:
  enum class State : uint8_t { Off, Lobby, Playing, Paused, Ended };
  static constexpr uint32_t kRejoinMs = 20000;

  explicit Party(Radio& r) : radio_(r) {}

  void open(const PartyConfig& cfg, uint32_t myId, StarSign mySign, uint32_t entropy);
  void close();
  void tick(uint32_t now);

  State state() const { return state_; }

  // Lobby
  int count() const { return n_; }
  int me() const { return me_; }
  bool linked() const { return n_ > 1; }
  uint8_t confirmHeart() const { return confirm_; }  // two players: both press this one
  Mask readyMask() const { return ready_; }
  void setReady();
  const Player& player(int i) const { return players_[i]; }

  // Playing. All of these are the same on every device.
  uint32_t seed() const { return seed_; }
  uint32_t options() const { return options_; }
  Mask alive() const { return alive_; }
  bool isAlive(int i) const { return alive_ & (1u << i); }
  int nextAlive(int from) const;
  void send(uint8_t type, const uint8_t* data = nullptr, uint8_t len = 0);
  void send1(uint8_t type, uint8_t value) { send(type, &value, 1); }
  bool next(PartyEvent& e);
  bool leading() const { return role_ == Role::Leader; }

 private:
  enum class Role : uint8_t { None, Leader, Member };
  struct Seen {
    uint32_t id = 0, session = 0, at = 0;
    int peer = -1;
    uint8_t size = 0, flags = 0;
  };
  struct Conn {
    int conn = -1;
    int player = -1;  // -1 until it says hello
    uint32_t since = 0;
  };
  struct Logged {
    uint16_t seq;
    uint8_t counter;
    PartyEvent e;
  };

  void beacon();
  void onSeen(const RadioEvent& r);
  void onData(const RadioEvent& r);
  void onMemberData(int slot, const uint8_t* d, int len);
  void onLeaderData(const uint8_t* d, int len);
  void onGone(int conn);
  void lobbyTick();
  void playTick();
  void sequence(uint8_t from, uint8_t counter, const PartyEvent& e);
  void sendSeq(int conn, const Logged& l);
  void toAll(const uint8_t* d, uint8_t len);
  void welcome(int conn);
  void sendRoster();
  void sendReady();
  void resetLobby();
  void dropStrangers(uint32_t olderThan);
  void dropMembers(bool say);
  void removePlayer(int i);
  void playerLeft(int i);
  void start();
  void checkResume();
  bool outranks(const Seen& s) const;
  int slotOf(int conn) const;
  int indexOf(uint32_t id) const;
  void transmit(const PartyEvent& e, uint8_t counter);

  Radio& radio_;
  PartyConfig cfg_;
  State state_ = State::Off;
  Role role_ = Role::None;
  uint32_t now_ = 0, opened_ = 0, myId_ = 0, entropy_ = 1;
  StarSign mySign_;
  Player players_[kMaxParty];
  int n_ = 0, me_ = 0;
  uint8_t confirm_ = 0;
  Mask ready_ = 0, alive_ = 0, absent_ = 0;
  uint32_t rosterAt_ = 0, session_ = 0, seed_ = 0, options_ = 0;
  uint32_t lostAt_ = 0, retryAt_ = 0, absentAt_[kMaxParty] = {};
  static constexpr int kSeen = 10;
  Seen seen_[kSeen];
  Conn conns_[kMaxParty];  // leader: members. Member: slot 0 is the leader.
  bool connecting_ = false;
  uint32_t connectAt_ = 0;
  uint32_t wanted_ = 0;  // who connect() is aimed at
  uint16_t seq_ = 0;     // leader: next to hand out. Member: next expected.
  uint8_t counter_ = 0;
  uint8_t lastCounter_[kMaxParty] = {};
  std::deque<Logged> log_;
  std::deque<PartyEvent> inbox_;
  std::deque<Logged> pending_;  // sent to the leader, not echoed yet
  bool remotePause_ = false;
};

}  // namespace rtp
