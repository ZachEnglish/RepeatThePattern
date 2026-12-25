#include <cstring>

#include "ble_radio.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "shell.h"
#include "wifi_updater.h"

namespace {

const char* TAG = "game";

class BoardPlatform : public rtp::Platform {
 public:
  void begin() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(nvs_open("game", NVS_READWRITE, &nvs_));
    battery_.begin();
  }
  uint32_t deviceId() override {
    uint8_t m[6];
    esp_read_mac(m, ESP_MAC_BT);
    uint32_t id = m[2] | m[3] << 8 | m[4] << 16 | static_cast<uint32_t>(m[5]) << 24;
    return id ? id : 1;
  }
  uint32_t random() override { return esp_random(); }
  bool load(const char* key, void* data, size_t len) override {
    size_t n = 0;
    if (nvs_get_blob(nvs_, key, nullptr, &n) != ESP_OK || n != len) return false;
    return nvs_get_blob(nvs_, key, data, &n) == ESP_OK;
  }
  void save(const char* key, const void* data, size_t len) override {
    if (nvs_set_blob(nvs_, key, data, len) != ESP_OK || nvs_commit(nvs_) != ESP_OK) ESP_LOGW(TAG, "could not save %s", key);
  }
  rtp::Power power() override { return battery_.read(); }
  void restart() override {
    updater_.stop();
    esp_restart();
  }
  rtp::Radio& radio() override { return radio_; }
  rtp::Updater& updater() override { return updater_; }

 private:
  nvs_handle_t nvs_ = 0;
  board::Battery battery_;
  BleRadio radio_;
  WifiUpdater updater_{battery_};
};

BoardPlatform platform;
board::Lights lights;
board::Buzzer buzzer;

}  // namespace

extern "C" void app_main() {
  board::beginButtons();
  vTaskDelay(pdMS_TO_TICKS(5));
  // Holding the middle heart while switching on starts the hardware check.
  bool check = board::readButtons() == rtp::bit(rtp::Green);
  lights.begin();
  buzzer.begin();
  platform.begin();

  static rtp::Shell shell(platform);
  shell.begin(board::millis(), check);
  esp_task_wdt_add(nullptr);
  bool confirmed = false;
  uint32_t started = board::millis();
  TickType_t tick = xTaskGetTickCount();
  for (;;) {
    shell.tick(board::millis(), board::readButtons());
    if (shell.asleep()) {
      buzzer.set(0, 0);
      lights.off();
      esp_task_wdt_delete(nullptr);
      board::sleepUntilPress();
      esp_task_wdt_add(nullptr);
      shell.wake(board::millis());
      tick = xTaskGetTickCount();
      continue;
    }
    lights.show(shell.canvas(), shell.brightness());
    buzzer.set(shell.hz(), shell.volume());
    if (!confirmed && board::millis() - started > 4000) {
      // Everything started and the loop is running: keep this version. Until this point a restart
      // would bring the previous one back.
      confirmed = true;
      esp_ota_mark_app_valid_cancel_rollback();
    }
    esp_task_wdt_reset();
    if (xTaskGetTickCount() - tick > pdMS_TO_TICKS(50)) tick = xTaskGetTickCount();  // do not race to catch up
    vTaskDelayUntil(&tick, pdMS_TO_TICKS(10));
  }
}
