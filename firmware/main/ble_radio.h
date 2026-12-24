// rtp::Radio over Bluetooth Low Energy (NimBLE).
//
// Beacons are ordinary advertisements. The device that connects writes to the other's one
// characteristic, and answers come back as notifications on it. No pairing and no names.
#pragma once
#include <deque>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "host/ble_hs.h"
#include "platform.h"

class BleRadio : public rtp::Radio {
 public:
  void start() override;
  void stop() override;
  void advertise(const uint8_t* data, uint8_t len) override;
  void listen(bool on) override;
  void connect(int peer) override;
  void disconnect(int conn) override;
  bool send(int conn, const uint8_t* data, uint8_t len) override;
  bool poll(rtp::RadioEvent& e) override;

 private:
  static constexpr int kSlots = 6, kPeers = 12;
  struct Out {
    uint8_t len;
    uint8_t d[kMaxLen];
  };
  struct Slot {
    // Shared with the Bluetooth task
    volatile bool used = false;
    volatile bool ready = false;  // Connected has been reported
    bool outgoing = false;
    uint16_t handle = 0, attr = 0;
    uint8_t generation = 0;
    // Game task only
    std::deque<Out> out;
    uint8_t outGeneration = 0;
  };
  static int onGap(ble_gap_event* ev, void* self);
  static int onChr(uint16_t conn, const ble_gatt_error* err, const ble_gatt_chr* chr, void* self);
  static int onWrite(uint16_t conn, uint16_t attr, ble_gatt_access_ctxt* ctxt, void* self);
  static void onSync();
  static void hostTask(void*);
  int gap(ble_gap_event* ev);
  void push(const rtp::RadioEvent& e);
  int idOf(int slot) const { return slot + kSlots * slots_[slot].generation; }
  int slotOfId(int id) const;
  int slotOfHandle(uint16_t h) const;
  int claim(uint16_t handle, bool outgoing);
  void receive(uint16_t handle, os_mbuf* om);
  void failOutgoing();
  void flush();
  void keepGoing();

  friend struct BleGatt;
  QueueHandle_t q_ = nullptr;
  SemaphoreHandle_t done_ = nullptr;
  Slot slots_[kSlots];
  ble_addr_t peers_[kPeers] = {};
  int peerCount_ = 0, peerNext_ = 0;
  uint8_t ad_[24] = {};
  uint8_t adLen_ = 0;
  bool adDirty_ = false, listen_ = false, on_ = false;
  volatile bool synced_ = false, dialing_ = false;
  uint32_t retryAt_ = 0;
};
