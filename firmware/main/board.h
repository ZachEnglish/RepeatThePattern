// The parts of board v0.8: lights, buzzer, buttons, battery and sleep.
#pragma once
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "platform.h"
#include "types.h"

namespace board {

// From hardware/pcb/v0.8/NETS.md and the ESP32-C3-WROOM-02 pin table.
constexpr gpio_num_t kButtons[rtp::kHearts] = {GPIO_NUM_9, GPIO_NUM_0, GPIO_NUM_1, GPIO_NUM_3, GPIO_NUM_10};
constexpr gpio_num_t kLedData = GPIO_NUM_6;
constexpr gpio_num_t kLedEnable = GPIO_NUM_20;
constexpr gpio_num_t kBuzzer = GPIO_NUM_7;
constexpr gpio_num_t kVbusSense = GPIO_NUM_5;
constexpr adc_channel_t kBatterySense = ADC_CHANNEL_4;  // IO4, through a 100k/100k divider

class Lights {
 public:
  void begin();
  // brightness is the settings slider, 0..3
  void show(const rtp::Canvas& c, int brightness);
  void off();  // also cuts their power

 private:
  void power(bool on);
  spi_device_handle_t spi_ = nullptr;
  uint8_t* buf_ = nullptr;
  bool on_ = false;
  rtp::Color last_[rtp::kStars];
  int lastBrightness_ = -1;
  uint32_t sentAt_ = 0;
};

class Buzzer {
 public:
  void begin();
  void set(uint16_t hz, int volume);  // volume 0..3

 private:
  uint16_t hz_ = 0;
  int volume_ = -1;
};

class Battery {
 public:
  void begin();
  rtp::Power read();  // cheap to call every frame

 private:
  adc_oneshot_unit_handle_t adc_ = nullptr;
  adc_cali_handle_t cali_ = nullptr;
  uint32_t readAt_ = 0;
  rtp::Power p_;
  int smooth_ = 0;
};

void beginButtons();
rtp::Mask readButtons();
uint32_t millis();
// Returns when a heart is pressed or USB is plugged in.
void sleepUntilPress();

}  // namespace board
