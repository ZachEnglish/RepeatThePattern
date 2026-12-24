#include "ble_radio.h"

#include <cstring>

#include "board.h"
#include "esp_log.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char* TAG = "radio";
static BleRadio* self_;  // NimBLE's sync callback carries no argument
static uint16_t ourAttr_;

// 6e1c0001-52f4-4b8e-9d0a-7b3a5c9e2f10 and ...0002...
static const ble_uuid128_t kService =
    BLE_UUID128_INIT(0x10, 0x2f, 0x9e, 0x5c, 0x3a, 0x7b, 0x0a, 0x9d, 0x8e, 0x4b, 0xf4, 0x52, 0x01, 0x00, 0x1c, 0x6e);
static const ble_uuid128_t kMoves =
    BLE_UUID128_INIT(0x10, 0x2f, 0x9e, 0x5c, 0x3a, 0x7b, 0x0a, 0x9d, 0x8e, 0x4b, 0xf4, 0x52, 0x02, 0x00, 0x1c, 0x6e);

struct BleGatt {
  static const ble_gatt_svc_def* table() {
    static ble_gatt_chr_def chr[2] = {};
    static ble_gatt_svc_def svc[2] = {};
    chr[0].uuid = &kMoves.u;
    chr[0].access_cb = BleRadio::onWrite;
    chr[0].flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_NOTIFY;
    chr[0].val_handle = &ourAttr_;
    svc[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
    svc[0].uuid = &kService.u;
    svc[0].characteristics = chr;
    return svc;
  }
};

void BleRadio::hostTask(void*) {
  nimble_port_run();  // returns after nimble_port_stop()
  nimble_port_freertos_deinit();
}

void BleRadio::onSync() {
  ble_hs_util_ensure_addr(0);
  self_->synced_ = true;
}

void BleRadio::start() {
  if (on_) return;
  self_ = this;
  if (!q_) q_ = xQueueCreate(48, sizeof(rtp::RadioEvent));
  xQueueReset(q_);
  for (auto& s : slots_) {
    s.used = false;
    s.ready = false;
    s.out.clear();
  }
  peerCount_ = peerNext_ = 0;
  adLen_ = 0;
  listen_ = false;
  synced_ = false;
  dialing_ = false;
  esp_err_t err = nimble_port_init();
  if (err != ESP_OK) {
    // The lobby just keeps looking; the player can leave as usual.
    ESP_LOGE(TAG, "Bluetooth did not start: %s", esp_err_to_name(err));
    return;
  }
  on_ = true;
  ble_hs_cfg.sync_cb = onSync;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  ESP_ERROR_CHECK(ble_gatts_count_cfg(BleGatt::table()) == 0 ? ESP_OK : ESP_FAIL);
  ESP_ERROR_CHECK(ble_gatts_add_svcs(BleGatt::table()) == 0 ? ESP_OK : ESP_FAIL);
  nimble_port_freertos_init(hostTask);
}

void BleRadio::stop() {
  if (!on_) return;
  // Let a last "goodbye" out before hanging up.
  for (int i = 0; i < 15; i++) {
    flush();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
  listen_ = false;
  adLen_ = 0;
  if (synced_) {
    if (ble_gap_adv_active()) ble_gap_adv_stop();
    if (ble_gap_disc_active()) ble_gap_disc_cancel();
    if (ble_gap_conn_active()) ble_gap_conn_cancel();
    for (auto& s : slots_)
      if (s.used) ble_gap_terminate(s.handle, BLE_ERR_REM_USER_CONN_TERM);
    for (int i = 0; i < 30; i++) {
      bool any = false;
      for (auto& s : slots_) any |= s.used;
      if (!any) break;
      vTaskDelay(pdMS_TO_TICKS(10));
    }
  }
  if (nimble_port_stop() == 0) nimble_port_deinit();
  on_ = false;
  synced_ = false;
  xQueueReset(q_);
}

void BleRadio::advertise(const uint8_t* data, uint8_t len) {
  if (len > sizeof ad_) len = sizeof ad_;
  if (len == adLen_ && (!len || !memcmp(ad_, data, len))) return;
  if (len) memcpy(ad_, data, len);
  adLen_ = len;
  adDirty_ = true;
}

void BleRadio::listen(bool on) { listen_ = on; }

// Bluetooth stops advertising whenever someone connects, and scanning while we connect. This
// puts both back the way the game wants them.
void BleRadio::keepGoing() {
  if (!synced_) return;
  uint32_t now = board::millis();
  if (static_cast<int32_t>(now - retryAt_) < 0) return;
  retryAt_ = now + 50;
  bool adv = ble_gap_adv_active();
  if (adv && (!adLen_ || adDirty_)) {
    ble_gap_adv_stop();
    adv = false;
  }
  if (!adv && adLen_) {
    uint8_t mfg[2 + sizeof ad_] = {0xFF, 0xFF};  // the company number for "none"
    memcpy(mfg + 2, ad_, adLen_);
    ble_hs_adv_fields f = {};
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.mfg_data = mfg;
    f.mfg_data_len = static_cast<uint8_t>(2 + adLen_);
    ble_gap_adv_params p = {};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = BLE_GAP_ADV_ITVL_MS(90);
    p.itvl_max = BLE_GAP_ADV_ITVL_MS(130);
    if (ble_gap_adv_set_fields(&f) == 0 &&
        ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, nullptr, BLE_HS_FOREVER, &p, onGap, this) == 0)
      adDirty_ = false;
  } else if (!adLen_) {
    adDirty_ = false;
  }
  bool scan = ble_gap_disc_active();
  if (listen_ && !scan && !dialing_) {
    ble_gap_disc_params d = {};
    d.itvl = BLE_GAP_SCAN_ITVL_MS(100);
    d.window = BLE_GAP_SCAN_WIN_MS(60);
    d.passive = 1;
    d.filter_duplicates = 0;
    ble_gap_disc(BLE_OWN_ADDR_PUBLIC, BLE_HS_FOREVER, &d, onGap, this);
  } else if (!listen_ && scan) {
    ble_gap_disc_cancel();
  }
}

int BleRadio::slotOfId(int id) const {
  if (id < 0) return -1;
  int s = id % kSlots;
  return slots_[s].used && idOf(s) == id ? s : -1;
}

int BleRadio::slotOfHandle(uint16_t h) const {
  for (int i = 0; i < kSlots; i++)
    if (slots_[i].used && slots_[i].handle == h) return i;
  return -1;
}

int BleRadio::claim(uint16_t handle, bool outgoing) {
  for (int i = 0; i < kSlots; i++) {
    Slot& s = slots_[i];
    if (s.used) continue;
    s.generation++;
    s.handle = handle;
    s.attr = 0;
    s.outgoing = outgoing;
    s.ready = false;
    s.used = true;
    return i;
  }
  return -1;
}

void BleRadio::push(const rtp::RadioEvent& e) {
  // Beacons are repeated all the time, so they give way when the game falls behind.
  if (e.type == rtp::RadioEvent::Seen && uxQueueSpacesAvailable(q_) < 32) return;
  if (xQueueSend(q_, &e, pdMS_TO_TICKS(200)) != pdTRUE) ESP_LOGE(TAG, "lost an event");
}

void BleRadio::failOutgoing() {
  dialing_ = false;
  rtp::RadioEvent e;
  e.type = rtp::RadioEvent::ConnectFailed;
  push(e);
}

void BleRadio::connect(int peer) {
  int rc = BLE_HS_ENOTSYNCED;
  if (synced_ && !dialing_ && peer >= 0 && peer < peerCount_) {
    if (ble_gap_disc_active()) ble_gap_disc_cancel();
    dialing_ = true;
    ble_gap_conn_params p = {};
    p.scan_itvl = BLE_GAP_SCAN_ITVL_MS(60);
    p.scan_window = BLE_GAP_SCAN_WIN_MS(60);
    p.itvl_min = BLE_GAP_CONN_ITVL_MS(15);
    p.itvl_max = BLE_GAP_CONN_ITVL_MS(30);
    p.supervision_timeout = BLE_GAP_SUPERVISION_TIMEOUT_MS(2000);
    ble_addr_t addr = peers_[peer];
    rc = ble_gap_connect(BLE_OWN_ADDR_PUBLIC, &addr, 3000, &p, onGap, this);
  }
  if (rc) {
    ESP_LOGW(TAG, "connect: %d", rc);
    failOutgoing();
  }
}

void BleRadio::disconnect(int conn) {
  int s = slotOfId(conn);
  if (s < 0) return;
  for (int i = 0; i < 5 && !slots_[s].out.empty(); i++) {
    flush();
    if (!slots_[s].out.empty()) vTaskDelay(pdMS_TO_TICKS(5));
  }
  // Give the last message a connection event to leave in.
  vTaskDelay(pdMS_TO_TICKS(40));
  ble_gap_terminate(slots_[s].handle, BLE_ERR_REM_USER_CONN_TERM);
}

bool BleRadio::send(int conn, const uint8_t* data, uint8_t len) {
  int i = slotOfId(conn);
  if (i < 0 || len > kMaxLen) return false;
  Slot& s = slots_[i];
  if (s.outGeneration != s.generation) {
    s.out.clear();
    s.outGeneration = s.generation;
  }
  if (s.out.size() > 200) return false;
  Out o;
  o.len = len;
  memcpy(o.d, data, len);
  s.out.push_back(o);
  flush();
  return true;
}

// Bluetooth itself retries until a message arrives, but the send buffers are small. Whatever does
// not fit waits here, in order.
void BleRadio::flush() {
  for (auto& s : slots_) {
    if (!s.used || s.outGeneration != s.generation) continue;
    while (!s.out.empty()) {
      const Out& o = s.out.front();
      int rc;
      if (s.outgoing) {
        rc = ble_gattc_write_no_rsp_flat(s.handle, s.attr, o.d, o.len);
      } else {
        os_mbuf* om = ble_hs_mbuf_from_flat(o.d, o.len);
        rc = om ? ble_gatts_notify_custom(s.handle, ourAttr_, om) : BLE_HS_ENOMEM;
      }
      if (rc == BLE_HS_ENOMEM || rc == BLE_HS_EBUSY || rc == BLE_HS_EAGAIN) return;
      s.out.pop_front();  // sent, or the connection is gone and will say so
    }
  }
}

bool BleRadio::poll(rtp::RadioEvent& e) {
  if (!on_) return false;
  if (xQueueReceive(q_, &e, 0) == pdTRUE) return true;
  flush();
  keepGoing();
  return false;
}

void BleRadio::receive(uint16_t handle, os_mbuf* om) {
  int i = slotOfHandle(handle);
  if (i < 0) return;
  uint16_t len = 0;
  rtp::RadioEvent e;
  e.type = rtp::RadioEvent::Data;
  e.peer = idOf(i);
  if (ble_hs_mbuf_to_flat(om, e.data, sizeof e.data, &len) != 0) return;  // too long to be ours
  e.len = static_cast<uint8_t>(len);
  push(e);
}

int BleRadio::onWrite(uint16_t conn, uint16_t, ble_gatt_access_ctxt* ctxt, void*) {
  if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
  self_->receive(conn, ctxt->om);
  return 0;
}

int BleRadio::onChr(uint16_t conn, const ble_gatt_error* err, const ble_gatt_chr* chr, void* arg) {
  auto* r = static_cast<BleRadio*>(arg);
  int i = r->slotOfHandle(conn);
  if (i < 0) return 0;
  Slot& s = r->slots_[i];
  if (err->status == 0 && chr) {
    s.attr = chr->val_handle;
    return 0;
  }
  // Finished looking.
  if (s.ready) return 0;
  if (!s.attr) {
    ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);  // reported when it closes
    return 0;
  }
  s.ready = true;
  r->dialing_ = false;
  rtp::RadioEvent e;
  e.type = rtp::RadioEvent::Connected;
  e.peer = r->idOf(i);
  r->push(e);
  return 0;
}

int BleRadio::onGap(ble_gap_event* ev, void* arg) { return static_cast<BleRadio*>(arg)->gap(ev); }

int BleRadio::gap(ble_gap_event* ev) {
  rtp::RadioEvent e;
  switch (ev->type) {
    case BLE_GAP_EVENT_DISC: {
      ble_hs_adv_fields f;
      if (ble_hs_adv_parse_fields(&f, ev->disc.data, ev->disc.length_data) != 0) return 0;
      if (!f.mfg_data || f.mfg_data_len < 4 || f.mfg_data_len > 2 + kMaxLen) return 0;
      if (f.mfg_data[0] != 0xFF || f.mfg_data[1] != 0xFF || f.mfg_data[2] != 'R' || f.mfg_data[3] != 'P') return 0;
      int p = 0;
      while (p < peerCount_ && ble_addr_cmp(&peers_[p], &ev->disc.addr) != 0) p++;
      if (p == peerCount_) {
        if (peerCount_ < kPeers) peerCount_ = p + 1;
        else p = peerNext_, peerNext_ = (peerNext_ + 1) % kPeers;
        peers_[p] = ev->disc.addr;
      }
      e.type = rtp::RadioEvent::Seen;
      e.peer = p;
      e.len = static_cast<uint8_t>(f.mfg_data_len - 2);
      memcpy(e.data, f.mfg_data + 2, e.len);
      push(e);
      return 0;
    }
    case BLE_GAP_EVENT_CONNECT: {
      ble_gap_conn_desc d;
      bool ok = ev->connect.status == 0 && ble_gap_conn_find(ev->connect.conn_handle, &d) == 0;
      bool outgoing = ok ? d.role == BLE_GAP_ROLE_MASTER : dialing_;
      if (!ok) {
        if (outgoing) failOutgoing();
        return 0;
      }
      int i = claim(ev->connect.conn_handle, outgoing);
      if (i < 0) {
        ble_gap_terminate(ev->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        if (outgoing) failOutgoing();
        return 0;
      }
      if (outgoing) {
        int rc = ble_gattc_disc_chrs_by_uuid(ev->connect.conn_handle, 1, 0xFFFF, &kMoves.u, onChr, this);
        if (rc) ble_gap_terminate(ev->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        return 0;
      }
      slots_[i].ready = true;
      e.type = rtp::RadioEvent::Connected;
      e.peer = idOf(i);
      e.incoming = true;
      push(e);
      return 0;
    }
    case BLE_GAP_EVENT_DISCONNECT: {
      int i = slotOfHandle(ev->disconnect.conn.conn_handle);
      if (i < 0) return 0;
      bool ready = slots_[i].ready, outgoing = slots_[i].outgoing;
      int id = idOf(i);
      slots_[i].used = false;
      if (ready) {
        e.type = rtp::RadioEvent::Disconnected;
        e.peer = id;
        push(e);
      } else if (outgoing) {
        failOutgoing();
      }
      return 0;
    }
    case BLE_GAP_EVENT_NOTIFY_RX:
      receive(ev->notify_rx.conn_handle, ev->notify_rx.om);
      return 0;
    default: return 0;
  }
}
