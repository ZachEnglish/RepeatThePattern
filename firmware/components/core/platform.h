// What the games need from the machine they run on. main/ implements this for the real board and
// test/ implements it for simulated devices.
#pragma once
#include "types.h"

namespace rtp {

struct RadioEvent {
  enum Type : uint8_t { Seen, Connected, ConnectFailed, Disconnected, Data } type = Seen;
  // Seen: a handle to pass to connect(). Otherwise: the connection.
  int peer = -1;
  bool incoming = false;  // Connected: the other side called us
  uint8_t len = 0;
  uint8_t data[20] = {};
};

// Short-range radio. Messages on a connection arrive in order and are at most 20 bytes.
class Radio {
 public:
  static constexpr int kMaxLen = 20;
  virtual ~Radio() = default;
  virtual void start() = 0;  // begins listening for beacons
  virtual void stop() = 0;   // sends what is queued, then drops all connections
  virtual void advertise(const uint8_t* data, uint8_t len) = 0;  // len 0 = go quiet
  virtual void listen(bool on) = 0;
  virtual void connect(int peer) = 0;  // answers with Connected or ConnectFailed
  virtual void disconnect(int conn) = 0;
  virtual bool send(int conn, const uint8_t* data, uint8_t len) = 0;
  virtual bool poll(RadioEvent& e) = 0;
};

// Moves new firmware between devices.
class Updater {
 public:
  enum class State : uint8_t { Off, Waiting, Searching, Busy, Checking, Done, UpToDate, Failed, LowBattery };
  virtual ~Updater() = default;
  virtual void share() = 0;  // offer this device's firmware, and accept another from a computer
  virtual void get() = 0;    // look for a sharing device and copy its firmware if it is newer
  virtual void stop() = 0;
  virtual State state() = 0;
  virtual int progress() = 0;  // 0..100 while Busy
};

struct Power {
  uint16_t batteryMv = 3900;
  bool usb = false;
};

class Platform {
 public:
  virtual ~Platform() = default;
  virtual uint32_t deviceId() = 0;
  virtual uint32_t random() = 0;
  virtual bool load(const char* key, void* data, size_t len) = 0;
  virtual void save(const char* key, const void* data, size_t len) = 0;
  virtual Power power() = 0;
  virtual void restart() = 0;
  virtual Radio& radio() = 0;
  virtual Updater& updater() = 0;
};

}  // namespace rtp
