#include "party.h"

#include <cstring>

namespace rtp {
namespace {

enum Msg : uint8_t {
  Welcome = 1,  // leader: id4, size, flags(1 = game running), session4
  Hello,        // member: id4, color, tune, next seq2
  Roster,       // leader: index, n, confirm, id4, color, tune
  Ready,        // member: no data
  ReadyMask,    // leader: mask
  Start,        // leader: seed4, options4, session4
  Move,         // member: counter, type, data
  Seq,          // leader: seq2, from, counter, type, data
  Pause,        // leader
  Resume,       // leader
  Leave,        // either way: this device is quitting for good
};

constexpr uint8_t kClosed = 1, kRejoin = 2;
constexpr uint8_t kMagic0 = 'R', kMagic1 = 'P';
constexpr int kBeaconLen = 15;
constexpr uint32_t kFreshMs = 2500, kConnectMs = 6000, kHelloMs = 3000;
constexpr size_t kLogMax = 96;

void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint32_t get32(const uint8_t* p) {
  return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24;
}

}  // namespace

void Party::open(const PartyConfig& cfg, uint32_t myId, StarSign mySign, uint32_t entropy) {
  if (state_ != State::Off) close();
  cfg_ = cfg;
  myId_ = myId;
  mySign_ = mySign;
  entropy_ = entropy | 1;
  state_ = State::Lobby;
  opened_ = now_;
  session_ = 0;
  for (auto& s : seen_) s = Seen();
  radio_.start();
  radio_.listen(true);
  resetLobby();
}

void Party::resetLobby() {
  role_ = Role::None;
  for (auto& c : conns_) c = Conn();
  players_[0] = {myId_, mySign_};
  n_ = 1;
  me_ = 0;
  ready_ = 0;
  rosterAt_ = now_;
  beacon();
}

void Party::close() {
  if (state_ == State::Off) return;
  dropMembers(true);
  radio_.advertise(nullptr, 0);
  radio_.stop();
  state_ = State::Off;
  role_ = Role::None;
  connecting_ = false;
  inbox_.clear();
  log_.clear();
  pending_.clear();
  n_ = 0;
}

void Party::beacon() {
  bool playing = state_ == State::Playing || state_ == State::Paused;
  uint8_t flags = 0;
  if (playing) {
    // Only a member that lost its leader has something to say.
    if (role_ != Role::Member || conns_[0].conn >= 0) return radio_.advertise(nullptr, 0);
    flags = kRejoin;
  } else if (state_ != State::Lobby || role_ == Role::Member) {
    return radio_.advertise(nullptr, 0);
  } else if (n_ >= cfg_.max) {
    flags = kClosed;
  }
  uint8_t b[kBeaconLen] = {kMagic0, kMagic1, kPartyProtocol, cfg_.game, cfg_.rules, static_cast<uint8_t>(n_), flags};
  put32(b + 7, myId_);
  put32(b + 11, session_);
  radio_.advertise(b, kBeaconLen);
}

int Party::slotOf(int conn) const {
  for (int i = 0; i < kMaxParty; i++)
    if (conns_[i].conn == conn && conn >= 0) return i;
  return -1;
}

int Party::indexOf(uint32_t id) const {
  for (int i = 0; i < n_; i++)
    if (players_[i].id == id) return i;
  return -1;
}

// Bigger parties win, then the lower id. Exactly one side of any pair outranks the other.
bool Party::outranks(const Seen& s) const {
  if (s.size != n_) return s.size > n_;
  return s.id < myId_;
}

void Party::onSeen(const RadioEvent& r) {
  const uint8_t* d = r.data;
  if (r.len < kBeaconLen || d[0] != kMagic0 || d[1] != kMagic1 || d[2] != kPartyProtocol) return;
  if (d[3] != cfg_.game || d[4] != cfg_.rules) return;
  uint32_t id = get32(d + 7);
  if (id == myId_) return;
  Seen* slot = &seen_[0];
  for (auto& s : seen_) {
    if (s.id == id) {
      slot = &s;
      break;
    }
    if (s.at < slot->at) slot = &s;
  }
  *slot = {id, get32(d + 11), now_, r.peer, d[5], d[6]};
}

void Party::toAll(const uint8_t* d, uint8_t len) {
  for (auto& c : conns_)
    if (c.conn >= 0 && c.player >= 0) radio_.send(c.conn, d, len);
}

void Party::welcome(int conn) {
  bool playing = state_ == State::Playing || state_ == State::Paused;
  uint8_t m[11] = {Welcome};
  put32(m + 1, myId_);
  m[5] = static_cast<uint8_t>(n_);
  m[6] = playing;
  put32(m + 7, session_);
  radio_.send(conn, m, sizeof m);
}

void Party::sendRoster() {
  rosterAt_ = now_;
  ready_ = 0;
  for (int i = 0; i < n_; i++) {
    uint8_t m[10] = {Roster, static_cast<uint8_t>(i), static_cast<uint8_t>(n_), confirm_};
    put32(m + 4, players_[i].id);
    m[8] = players_[i].sign.color;
    m[9] = players_[i].sign.tune;
    toAll(m, sizeof m);
  }
  beacon();
}

void Party::sendReady() {
  uint8_t m[2] = {ReadyMask, ready_};
  toAll(m, sizeof m);
}

void Party::setReady() {
  if (state_ != State::Lobby || n_ < cfg_.min) return;
  if (role_ == Role::Leader) {
    if (ready_ & 1) return;
    ready_ |= 1;
    sendReady();
  } else if (role_ == Role::Member) {
    uint8_t m = Ready;
    radio_.send(conns_[0].conn, &m, 1);
  }
}

void Party::dropMembers(bool say) {
  for (auto& c : conns_) {
    if (c.conn < 0) continue;
    uint8_t m = Leave;
    if (say) radio_.send(c.conn, &m, 1);
    radio_.disconnect(c.conn);
    c = Conn();
  }
}

void Party::removePlayer(int i) {
  for (auto& c : conns_) {
    if (c.player == i) c = Conn();
    else if (c.player > i) c.player--;
  }
  for (int k = i; k + 1 < n_; k++) players_[k] = players_[k + 1];
  n_--;
  if (n_ == 1) role_ = Role::None;
  sendRoster();
}

void Party::onGone(int conn) {
  int slot = slotOf(conn);
  if (slot < 0) return;
  int who = conns_[slot].player;
  conns_[slot] = Conn();
  if (state_ == State::Lobby) {
    if (role_ == Role::Member) {
      resetLobby();
    } else if (who > 0) {
      removePlayer(who);
    }
  } else if (state_ == State::Playing || state_ == State::Paused) {
    if (role_ == Role::Member) {
      state_ = State::Paused;
      lostAt_ = now_;
      beacon();
    } else if (who > 0 && isAlive(who)) {
      absent_ |= static_cast<Mask>(1u << who);
      absentAt_[who] = now_;
      state_ = State::Paused;
      radio_.listen(true);
      uint8_t m = Pause;
      toAll(&m, 1);
    }
  }
}

void Party::start() {
  dropStrangers(0);
  seed_ = entropy_ * 2654435761u ^ now_;
  if (!seed_) seed_ = 1;
  options_ = cfg_.options;
  session_ = seed_ ^ myId_;
  uint8_t m[13] = {Start};
  put32(m + 1, seed_);
  put32(m + 5, options_);
  put32(m + 9, session_);
  toAll(m, sizeof m);
  alive_ = static_cast<Mask>((1u << n_) - 1);
  absent_ = 0;
  seq_ = 0;
  counter_ = 0;
  memset(lastCounter_, 0, sizeof lastCounter_);
  log_.clear();
  inbox_.clear();
  pending_.clear();
  state_ = State::Playing;
  radio_.listen(false);
  beacon();
}

// Someone who connected but never said hello is not one of ours.
void Party::dropStrangers(uint32_t olderThan) {
  for (auto& c : conns_) {
    if (c.conn >= 0 && c.player < 0 && now_ - c.since >= olderThan) {
      radio_.disconnect(c.conn);
      c = Conn();
    }
  }
}

void Party::lobbyTick() {
  if (role_ == Role::Member) return;
  dropStrangers(kHelloMs);
  bool beaten = false;
  const Seen* pick = nullptr;
  for (auto& s : seen_) {
    if (!s.id || now_ - s.at > kFreshMs || s.flags) continue;
    if (outranks(s)) beaten = true;
    else if (s.size == 1 && indexOf(s.id) < 0 && (!pick || s.id < pick->id)) pick = &s;
  }
  if (beaten) {
    if (n_ > 1 && n_ < cfg_.max) {
      dropMembers(true);
      resetLobby();
    }
    return;
  }
  bool helloDue = false;
  for (auto& c : conns_) helloDue |= c.conn >= 0 && c.player < 0;
  if (pick && !connecting_ && !helloDue && n_ < cfg_.max && now_ - opened_ > 700 &&
      static_cast<int32_t>(now_ - retryAt_) >= 0) {
    connecting_ = true;
    connectAt_ = now_;
    wanted_ = pick->id;
    radio_.connect(pick->peer);
  }
  if (role_ == Role::Leader && n_ >= cfg_.min && ready_ == (1u << n_) - 1) {
    // A bigger group gets a moment for the last friend to appear.
    if (n_ == cfg_.max || now_ - rosterAt_ > 4000) start();
  }
}

void Party::playTick() {
  if (role_ == Role::Member) {
    if (conns_[0].conn < 0 && now_ - lostAt_ > kRejoinMs) {
      state_ = State::Ended;
      beacon();
    }
    return;
  }
  dropStrangers(kHelloMs);
  for (int i = 1; i < n_; i++)
    if ((absent_ >> i & 1) && now_ - absentAt_[i] > kRejoinMs) playerLeft(i);
  if (state_ != State::Paused || connecting_ || static_cast<int32_t>(now_ - retryAt_) < 0) return;
  for (auto& s : seen_) {
    if (!s.id || now_ - s.at > kFreshMs || !(s.flags & kRejoin) || s.session != session_) continue;
    int i = indexOf(s.id);
    if (i < 1 || !(absent_ >> i & 1)) continue;
    bool open = false;
    for (auto& c : conns_) open |= c.conn >= 0 && c.player < 0;
    if (open) break;
    connecting_ = true;
    connectAt_ = now_;
    wanted_ = s.id;
    radio_.connect(s.peer);
    break;
  }
}

void Party::playerLeft(int i) {
  if (!isAlive(i)) return;
  absent_ &= static_cast<Mask>(~(1u << i));
  PartyEvent e;
  e.type = PartyEvent::kLeft;
  sequence(static_cast<uint8_t>(i), 0, e);
  checkResume();
}

void Party::checkResume() {
  if (state_ != State::Paused || absent_) return;
  state_ = State::Playing;
  radio_.listen(false);
  uint8_t m = Resume;
  toAll(&m, 1);
}

void Party::sendSeq(int conn, const Logged& l) {
  uint8_t m[Radio::kMaxLen] = {Seq,      static_cast<uint8_t>(l.seq), static_cast<uint8_t>(l.seq >> 8),
                               l.e.from, l.counter,                   l.e.type};
  memcpy(m + 6, l.e.data, l.e.len);
  radio_.send(conn, m, static_cast<uint8_t>(6 + l.e.len));
}

// Leader only: gives the move its place in the order and tells everyone.
void Party::sequence(uint8_t from, uint8_t counter, const PartyEvent& e) {
  Logged l{seq_++, counter, e};
  l.e.from = from;
  log_.push_back(l);
  if (log_.size() > kLogMax) log_.pop_front();
  for (auto& c : conns_)
    if (c.conn >= 0 && c.player >= 0) sendSeq(c.conn, l);
  inbox_.push_back(l.e);
}

void Party::transmit(const PartyEvent& e, uint8_t counter) {
  if (conns_[0].conn < 0) return;
  uint8_t m[Radio::kMaxLen] = {Move, counter, e.type};
  memcpy(m + 3, e.data, e.len);
  radio_.send(conns_[0].conn, m, static_cast<uint8_t>(3 + e.len));
}

void Party::send(uint8_t type, const uint8_t* data, uint8_t len) {
  if (state_ != State::Playing && state_ != State::Paused) return;
  PartyEvent e;
  e.type = type;
  e.len = len > PartyEvent::kMaxData ? PartyEvent::kMaxData : len;
  if (data) memcpy(e.data, data, e.len);
  counter_++;
  if (role_ == Role::Leader) {
    sequence(0, counter_, e);
  } else {
    pending_.push_back({0, counter_, e});
    transmit(e, counter_);
  }
}

bool Party::next(PartyEvent& e) {
  if (inbox_.empty()) return false;
  e = inbox_.front();
  inbox_.pop_front();
  // Applied here, not on arrival, so that alive() changes at the same point in every game.
  if (e.type == PartyEvent::kLeft) {
    alive_ &= static_cast<Mask>(~(1u << e.from));
    if (countBits(alive_) < cfg_.min) state_ = State::Ended;
  }
  return true;
}

int Party::nextAlive(int from) const {
  for (int k = 1; k <= n_; k++)
    if (isAlive((from + k) % n_)) return (from + k) % n_;
  return from;
}

// Messages that reach the leader (or a device that still thinks it might lead).
void Party::onMemberData(int slot, const uint8_t* d, int len) {
  Conn& c = conns_[slot];
  bool playing = state_ == State::Playing || state_ == State::Paused;
  switch (d[0]) {
    case Hello: {
      if (len < 9 || c.player >= 0) return;
      uint32_t id = get32(d + 1);
      StarSign sign{static_cast<Mask>(d[5] & kAllHearts), d[6]};
      if (playing) {
        int i = indexOf(id);
        uint16_t from = static_cast<uint16_t>(d[7] | d[8] << 8);
        bool have = from == seq_ || (!log_.empty() && static_cast<uint16_t>(from - log_.front().seq) < log_.size());
        if (i < 1 || !(absent_ >> i & 1) || !have) {
          uint8_t m = Leave;
          radio_.send(c.conn, &m, 1);
          radio_.disconnect(c.conn);
          c = Conn();
          return;
        }
        c.player = i;
        for (auto& l : log_)
          if (static_cast<int16_t>(l.seq - from) >= 0) sendSeq(c.conn, l);
        absent_ &= static_cast<Mask>(~(1u << i));
        if (absent_) {
          uint8_t m = Pause;
          radio_.send(c.conn, &m, 1);
        }
        checkResume();
        return;
      }
      if (n_ >= cfg_.max || indexOf(id) >= 0) {
        radio_.disconnect(c.conn);
        c = Conn();
        return;
      }
      if (n_ == 1) confirm_ = static_cast<uint8_t>((entropy_ >> 5 ^ now_) % kHearts);
      role_ = Role::Leader;
      c.player = n_;
      players_[n_++] = {id, sign};
      sendRoster();
      return;
    }
    case Ready:
      if (state_ == State::Lobby && c.player > 0) {
        ready_ |= static_cast<Mask>(1u << c.player);
        sendReady();
      }
      return;
    case Move: {
      if (!playing || c.player < 1 || len < 3 || !isAlive(c.player)) return;
      if (static_cast<int8_t>(d[1] - lastCounter_[c.player]) <= 0 || d[2] == PartyEvent::kLeft) return;
      lastCounter_[c.player] = d[1];
      PartyEvent e;
      e.type = d[2];
      e.len = static_cast<uint8_t>(len - 3 > PartyEvent::kMaxData ? PartyEvent::kMaxData : len - 3);
      memcpy(e.data, d + 3, e.len);
      sequence(static_cast<uint8_t>(c.player), d[1], e);
      return;
    }
    case Leave: {
      int who = c.player;
      radio_.disconnect(c.conn);
      c = Conn();
      if (who < 1) return;
      if (playing) playerLeft(who);
      else if (state_ == State::Lobby) removePlayer(who);
      return;
    }
    default: return;
  }
}

void Party::onLeaderData(const uint8_t* d, int len) {
  bool playing = state_ == State::Playing || state_ == State::Paused;
  switch (d[0]) {
    case Roster: {
      if (state_ != State::Lobby || len < 10 || d[1] >= kMaxParty || d[2] > kMaxParty) return;
      n_ = d[2];
      confirm_ = d[3] % kHearts;
      players_[d[1]] = {get32(d + 4), {static_cast<Mask>(d[8] & kAllHearts), d[9]}};
      if (players_[d[1]].id == myId_) me_ = d[1];
      ready_ = 0;
      return;
    }
    case ReadyMask:
      if (state_ == State::Lobby && len >= 2) ready_ = d[1];
      return;
    case Start:
      if (state_ != State::Lobby || len < 13) return;
      seed_ = get32(d + 1);
      options_ = get32(d + 5);
      session_ = get32(d + 9);
      alive_ = static_cast<Mask>((1u << n_) - 1);
      seq_ = 0;
      counter_ = 0;
      inbox_.clear();
      pending_.clear();
      remotePause_ = false;
      state_ = State::Playing;
          radio_.listen(false);
      return;
    case Seq: {
      if (!playing || len < 6) return;
      uint16_t s = static_cast<uint16_t>(d[1] | d[2] << 8);
      if (s != seq_) return;  // a repeat from before a reconnect
      seq_++;
      PartyEvent e;
      e.from = d[3];
      e.type = d[5];
      if (e.from >= n_) return;
      e.len = static_cast<uint8_t>(len - 6 > PartyEvent::kMaxData ? PartyEvent::kMaxData : len - 6);
      memcpy(e.data, d + 6, e.len);
      if (e.from == me_ && e.type != PartyEvent::kLeft)
        while (!pending_.empty() && static_cast<int8_t>(d[4] - pending_.front().counter) >= 0) pending_.pop_front();
      inbox_.push_back(e);
      return;
    }
    case Pause:
      if (playing) {
        state_ = State::Paused;
        remotePause_ = true;
      }
      return;
    case Resume:
      if (!playing) return;
      state_ = State::Playing;
      remotePause_ = false;
      return;
    case Leave:
      radio_.disconnect(conns_[0].conn);
      conns_[0] = Conn();
      if (playing) state_ = State::Ended;
      else if (state_ == State::Lobby) resetLobby();
      return;
    default: return;
  }
}

void Party::onData(const RadioEvent& r) {
  int slot = slotOf(r.peer);
  if (slot < 0 || !r.len) return;
  if (r.data[0] == Welcome) {
    if (r.len < 11 || conns_[slot].player != -2) return;
    uint32_t id = get32(r.data + 1);
    bool running = r.data[6];
    bool playing = state_ == State::Playing || state_ == State::Paused;
    bool ok;
    if (playing) {
      ok = running && role_ == Role::Member && get32(r.data + 7) == session_;
    } else {
      Seen s;
      s.id = id;
      s.size = r.data[5];
      ok = !running && state_ == State::Lobby && role_ != Role::Member && n_ < cfg_.max && outranks(s);
    }
    if (!ok) {
      radio_.disconnect(r.peer);
      conns_[slot] = Conn();
      return;
    }
    if (!playing) {
      Conn keep = conns_[slot];
      conns_[slot] = Conn();
      dropMembers(true);
      conns_[0] = keep;
      role_ = Role::Member;
      n_ = 1;
    }
    conns_[0].player = 0;
    uint8_t m[9] = {Hello};
    put32(m + 1, myId_);
    m[5] = mySign_.color;
    m[6] = mySign_.tune;
    m[7] = static_cast<uint8_t>(playing ? seq_ : 0);
    m[8] = static_cast<uint8_t>((playing ? seq_ : 0) >> 8);
    radio_.send(conns_[0].conn, m, sizeof m);
    if (playing) {
      // The leader replays what we missed first, and drops any of these it already has.
      for (auto& p : pending_) transmit(p.e, p.counter);
      if (!remotePause_) state_ = State::Playing;
    }
    beacon();
    return;
  }
  if (role_ == Role::Member) onLeaderData(r.data, r.len);
  else onMemberData(slot, r.data, r.len);
}

void Party::tick(uint32_t now) {
  now_ = now;
  if (state_ == State::Off) return;
  RadioEvent r;
  while (state_ != State::Off && radio_.poll(r)) {
    switch (r.type) {
      case RadioEvent::Seen: onSeen(r); break;
      case RadioEvent::Connected: {
        if (!r.incoming) connecting_ = false;
        int slot = -1;
        bool playing = state_ == State::Playing || state_ == State::Paused;
        if (playing && role_ == Role::Member) {
          if (r.incoming && conns_[0].conn < 0) slot = 0;
        } else if (state_ == State::Lobby && role_ != Role::Member) {
          for (int i = kMaxParty - 1; i >= 0; i--)
            if (conns_[i].conn < 0) slot = i;
        } else if (playing && !r.incoming) {
          for (int i = kMaxParty - 1; i >= 0; i--)
            if (conns_[i].conn < 0) slot = i;
        }
        if (slot < 0) {
          radio_.disconnect(r.peer);
          break;
        }
        conns_[slot].conn = r.peer;
        conns_[slot].player = r.incoming ? -2 : -1;  // -2: waiting for its Welcome
        conns_[slot].since = now_;
        if (!r.incoming) welcome(r.peer);
        break;
      }
      case RadioEvent::ConnectFailed:
        connecting_ = false;
        retryAt_ = now_ + 300 + (myId_ ^ now_) % 400;
        for (auto& s : seen_)
          if (s.id == wanted_) s.at = now_ - kFreshMs - 1;
        break;
      case RadioEvent::Disconnected: onGone(r.peer); break;
      case RadioEvent::Data: onData(r); break;
    }
  }
  if (connecting_ && now_ - connectAt_ > kConnectMs) connecting_ = false;
  if (state_ == State::Lobby) lobbyTick();
  else if (state_ == State::Playing || state_ == State::Paused) playTick();
}

}  // namespace rtp
