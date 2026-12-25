#include "wifi_updater.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_task_wdt.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char* TAG = "update";
static constexpr size_t kChunk = 4096;
static constexpr uint16_t kMinMv = 3650;  // enough to finish writing on battery

static const char kPage[] = R"(<!doctype html><meta name=viewport content="width=device-width">
<title>Repeat The Pattern</title><style>body{font:18px system-ui;max-width:28em;margin:2em auto;padding:0 1em}
progress{width:100%}</style><h1>Repeat The Pattern</h1><p>This device runs version <b id=v>?</b>.</p>
<p>Choose <b>repeat-the-pattern.bin</b> to update it.</p><p><input type=file id=f accept=.bin>
<p><button id=b>Update</button><p><progress id=p max=100 value=0></progress><p id=m></p><script>
let g=i=>document.getElementById(i);fetch('/version').then(r=>r.text()).then(t=>g('v').textContent=t);
g('b').onclick=()=>{let f=g('f').files[0];if(!f)return;let x=new XMLHttpRequest();x.open('POST','/update');
g('b').disabled=true;x.upload.onprogress=e=>g('p').value=100*e.loaded/e.total;
x.onload=()=>{g('m').textContent=x.responseText;g('b').disabled=false};
x.onerror=()=>{g('m').textContent='The connection was lost. Nothing was changed.';g('b').disabled=false};x.send(f)}</script>)";

static bool parse(const char* s, int v[3]) { return sscanf(s, "%d.%d.%d", &v[0], &v[1], &v[2]) == 3; }

static bool newer(const char* theirs, const char* ours) {
  int a[3], b[3];
  if (!parse(theirs, a) || !parse(ours, b)) return false;
  return std::lexicographical_compare(b, b + 3, a, a + 3);
}

// The size of the running version including its signature, which fills the 4 KB after the
// (padded) image.
static size_t runningSize() {
  const esp_partition_t* p = esp_ota_get_running_partition();
  esp_partition_pos_t pos = {p->address, p->size};
  esp_image_metadata_t meta = {};
  if (esp_image_get_metadata(&pos, &meta) != ESP_OK) return 0;
  size_t n = (meta.image_len + kChunk - 1) / kChunk * kChunk + kChunk;
  return n <= p->size ? n : 0;
}

// Writes an incoming version into the slot not in use. Nothing changes until finish() succeeds.
class Writer {
 public:
  ~Writer() {
    if (open_) esp_ota_abort(h_);
  }
  bool begin() {
    slot_ = esp_ota_get_next_update_partition(nullptr);
    open_ = slot_ && esp_ota_begin(slot_, OTA_WITH_SEQUENTIAL_WRITES, &h_) == ESP_OK;
    return open_;
  }
  bool write(const uint8_t* d, size_t n) { return esp_ota_write(h_, d, n) == ESP_OK; }
  bool finish() {
    open_ = false;
    if (esp_ota_end(h_) != ESP_OK) return false;  // checks the content and the signature
    esp_app_desc_t desc;
    if (esp_ota_get_partition_description(slot_, &desc) != ESP_OK) return false;
    if (strncmp(desc.project_name, esp_app_get_description()->project_name, sizeof desc.project_name) != 0) return false;
    return esp_ota_set_boot_partition(slot_) == ESP_OK;
  }

 private:
  const esp_partition_t* slot_ = nullptr;
  esp_ota_handle_t h_ = 0;
  bool open_ = false;
};

bool WifiUpdater::enoughPower() {
  rtp::Power p = battery_.read();
  if (p.usb || p.batteryMv >= kMinMv) return true;
  state_ = State::LowBattery;
  return false;
}

bool WifiUpdater::wifiOn(bool ap) {
  static esp_netif_t *apIf, *staIf;
  if (!apIf) {
    if (esp_netif_init() != ESP_OK || esp_event_loop_create_default() != ESP_OK) return false;
    apIf = esp_netif_create_default_wifi_ap();
    staIf = esp_netif_create_default_wifi_sta();
    if (!apIf || !staIf) return false;
  }
  wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
  init.nvs_enable = 0;  // remember nothing
  if (esp_wifi_init(&init) != ESP_OK) return false;
  wifi_ = true;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  if (esp_wifi_set_mode(ap ? WIFI_MODE_AP : WIFI_MODE_STA) != ESP_OK) return false;
  if (ap) {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    wifi_config_t c = {};
    c.ap.ssid_len = static_cast<uint8_t>(
        snprintf(reinterpret_cast<char*>(c.ap.ssid), sizeof c.ap.ssid, "%s%02X%02X", kNetwork, mac[4], mac[5]));
    strcpy(reinterpret_cast<char*>(c.ap.password), kPassword);
    c.ap.authmode = WIFI_AUTH_WPA2_PSK;
    c.ap.channel = 6;
    c.ap.max_connection = 4;
    if (esp_wifi_set_config(WIFI_IF_AP, &c) != ESP_OK) return false;
  }
  return esp_wifi_start() == ESP_OK;
}

// ---------------------------------------------------------------- Sharing

void WifiUpdater::share() {
  stop();
  progress_ = 0;
  state_ = State::Waiting;
  if (!enoughPower()) return;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.stack_size = 8192;
  c.recv_wait_timeout = c.send_wait_timeout = 4;  // stop() waits for this, and the watchdog waits 8 s
  if (!wifiOn(true) || httpd_start(&server_, &c) != ESP_OK) {
    state_ = State::Failed;
    return;
  }
  httpd_uri_t page = {"/", HTTP_GET, onPage, this};
  httpd_uri_t version = {"/version", HTTP_GET, onVersion, this};
  httpd_uri_t firmware = {"/firmware", HTTP_GET, onFirmware, this};
  httpd_uri_t upload = {"/update", HTTP_POST, onUpload, this};
  for (auto* u : {&page, &version, &firmware, &upload}) httpd_register_uri_handler(server_, u);
}

esp_err_t WifiUpdater::onPage(httpd_req_t* r) { return httpd_resp_send(r, kPage, sizeof kPage - 1); }

esp_err_t WifiUpdater::onVersion(httpd_req_t* r) {
  httpd_resp_set_type(r, "text/plain");
  return httpd_resp_sendstr(r, esp_app_get_description()->version);
}

esp_err_t WifiUpdater::onFirmware(httpd_req_t* r) {
  auto* me = static_cast<WifiUpdater*>(r->user_ctx);
  const esp_partition_t* p = esp_ota_get_running_partition();
  size_t size = runningSize();
  std::unique_ptr<char[]> buf(new (std::nothrow) char[kChunk]);
  if (!size || !buf || me->state_ == State::Done) return httpd_resp_send_500(r);
  char total[12];
  snprintf(total, sizeof total, "%u", static_cast<unsigned>(size));
  httpd_resp_set_type(r, "application/octet-stream");
  httpd_resp_set_hdr(r, "X-Size", total);
  me->progress_ = 0;
  me->state_ = State::Busy;
  esp_err_t err = ESP_OK;
  for (size_t at = 0; at < size && err == ESP_OK; at += kChunk) {
    if (me->quit_) err = ESP_FAIL;
    if (err == ESP_OK) err = esp_partition_read(p, at, buf.get(), kChunk);
    if (err == ESP_OK) err = httpd_resp_send_chunk(r, buf.get(), kChunk);
    me->progress_ = static_cast<int>(at * 100 / size);
  }
  if (err == ESP_OK) err = httpd_resp_send_chunk(r, nullptr, 0);
  me->state_ = State::Waiting;  // ready for the next friend
  return err;
}

esp_err_t WifiUpdater::onUpload(httpd_req_t* r) {
  auto* me = static_cast<WifiUpdater*>(r->user_ctx);
  std::unique_ptr<char[]> buf(new (std::nothrow) char[kChunk]);
  auto w = std::make_unique<Writer>();
  me->progress_ = 0;
  me->state_ = State::Busy;
  bool ok = buf && r->content_len > kChunk && w->begin();
  size_t left = r->content_len;
  int stalls = 0;
  while (ok && left && !me->quit_) {
    int n = httpd_req_recv(r, buf.get(), std::min(left, kChunk));
    if (n == HTTPD_SOCK_ERR_TIMEOUT && ++stalls < 3) continue;
    if (n <= 0) {
      me->state_ = State::Waiting;
      return ESP_FAIL;
    }
    stalls = 0;
    ok = w->write(reinterpret_cast<uint8_t*>(buf.get()), static_cast<size_t>(n));
    left -= static_cast<size_t>(n);
    me->progress_ = static_cast<int>((r->content_len - left) * 100 / r->content_len);
  }
  if (ok) me->state_ = State::Checking;
  ok = ok && !left && w->finish();
  if (!ok) {
    me->state_ = State::Waiting;
    httpd_resp_set_status(r, "400 Bad Request");
    httpd_resp_set_hdr(r, "Connection", "close");
    httpd_resp_sendstr(r, "That file was not accepted. Nothing was changed. Use a signed repeat-the-pattern.bin.");
    return ESP_FAIL;  // drops whatever is left of the file
  }
  httpd_resp_sendstr(r, "Done! The device is restarting. Open the update screen again to pass it on.");
  me->state_ = State::Done;
  return ESP_OK;
}

// ---------------------------------------------------------------- Getting

void WifiUpdater::get() {
  stop();
  progress_ = 0;
  state_ = State::Searching;
  if (!enoughPower()) return;
  if (!wifiOn(false)) {
    state_ = State::Failed;
    return;
  }
  quit_ = false;
  running_ = true;
  if (xTaskCreate(getTask, "update", 8192, this, 4, nullptr) != pdPASS) {
    running_ = false;
    state_ = State::Failed;
  }
}

void WifiUpdater::getTask(void* arg) {
  auto* me = static_cast<WifiUpdater*>(arg);
  while (!me->quit_ && !me->visit()) {
    esp_wifi_disconnect();
    if (me->state_ == State::Busy || me->state_ == State::Checking) me->state_ = State::Searching;
    for (int i = 0; i < 10 && !me->quit_; i++) vTaskDelay(pdMS_TO_TICKS(100));
  }
  me->running_ = false;
  vTaskDelete(nullptr);
}

static bool haveAddress() {
  esp_netif_ip_info_t ip;
  esp_netif_t* n = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  return n && esp_netif_get_ip_info(n, &ip) == ESP_OK && ip.ip.addr != 0;
}

bool WifiUpdater::visit() {
  if (esp_wifi_scan_start(nullptr, true) != ESP_OK) return false;
  uint16_t n = 20;
  std::unique_ptr<wifi_ap_record_t[]> found(new (std::nothrow) wifi_ap_record_t[n]);
  if (!found || esp_wifi_scan_get_ap_records(&n, found.get()) != ESP_OK) return false;
  const wifi_ap_record_t* best = nullptr;  // records come strongest first
  for (int i = 0; i < n && !best; i++)
    if (!strncmp(reinterpret_cast<char*>(found[i].ssid), kNetwork, strlen(kNetwork))) best = &found[i];
  if (!best) return false;

  wifi_config_t c = {};
  memcpy(c.sta.ssid, best->ssid, sizeof c.sta.ssid);
  strcpy(reinterpret_cast<char*>(c.sta.password), kPassword);
  c.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  if (esp_wifi_set_config(WIFI_IF_STA, &c) != ESP_OK || esp_wifi_connect() != ESP_OK) return false;
  for (int i = 0; i < 100 && !haveAddress(); i++) {
    if (quit_) return true;
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  if (!haveAddress()) return false;

  esp_http_client_config_t h = {};
  h.url = "http://192.168.4.1/version";
  h.timeout_ms = 4000;
  std::unique_ptr<esp_http_client, esp_err_t (*)(esp_http_client_handle_t)> http(esp_http_client_init(&h), esp_http_client_cleanup);
  if (!http) return false;
  char theirs[33] = {};
  if (esp_http_client_open(http.get(), 0) != ESP_OK) return false;
  esp_http_client_fetch_headers(http.get());
  int got = esp_http_client_read_response(http.get(), theirs, sizeof theirs - 1);
  if (esp_http_client_get_status_code(http.get()) != 200 || got <= 0) return false;
  esp_http_client_close(http.get());
  const char* ours = esp_app_get_description()->version;
  ESP_LOGI(TAG, "theirs %s, ours %s", theirs, ours);
  if (!newer(theirs, ours)) {
    state_ = State::UpToDate;
    return true;
  }

  esp_http_client_set_url(http.get(), "http://192.168.4.1/firmware");
  // The size is only for the progress display, so the slot size will do as an estimate.
  if (esp_http_client_open(http.get(), 0) != ESP_OK) return false;
  esp_http_client_fetch_headers(http.get());
  if (esp_http_client_get_status_code(http.get()) != 200) return false;
  std::unique_ptr<char[]> buf(new (std::nothrow) char[kChunk]);
  auto w = std::make_unique<Writer>();
  if (!buf || !w->begin()) {
    state_ = State::Failed;
    return true;
  }
  size_t expect = runningSize(), done = 0;
  if (!expect) expect = esp_ota_get_running_partition()->size;
  state_ = State::Busy;
  for (;;) {
    if (quit_) return true;
    int k = esp_http_client_read(http.get(), buf.get(), kChunk);
    if (k < 0) return false;
    if (k == 0) {
      if (esp_http_client_is_complete_data_received(http.get())) break;
      return false;
    }
    if (!w->write(reinterpret_cast<uint8_t*>(buf.get()), static_cast<size_t>(k))) return false;
    done += static_cast<size_t>(k);
    progress_ = static_cast<int>(std::min<size_t>(99, done * 100 / expect));
  }
  state_ = State::Checking;
  // A bad signature will not get better by trying again.
  state_ = w->finish() ? State::Done : State::Failed;
  return true;
}

void WifiUpdater::stop() {
  quit_ = true;
  while (running_) {
    vTaskDelay(pdMS_TO_TICKS(20));
    esp_task_wdt_reset();
  }
  esp_task_wdt_reset();
  if (server_) httpd_stop(server_);
  server_ = nullptr;
  if (wifi_) {
    esp_wifi_stop();
    esp_wifi_deinit();
    wifi_ = false;
  }
  quit_ = false;
  state_ = State::Off;
}
