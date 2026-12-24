#include "board.h"

#include <algorithm>
#include <cstring>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace board {

using rtp::Color;
using rtp::kStars;

uint32_t millis() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// ---------------------------------------------------------------- Lights

// The SPI peripheral makes the light signal, because its DMA cannot be disturbed by Bluetooth.
// At 3.2 MHz each light bit becomes four SPI bits: 1000 for 0 (0.31 us high), 1100 for 1 (0.63 us).
static constexpr int kDataBytes = kStars * 4 * 4;  // 32 bits per light, 4 SPI bits each
static constexpr int kResetBytes = 40;             // 100 us low
static constexpr int kBufBytes = kDataBytes + 2 * kResetBytes;

// The lights could draw over an amp in full white. Keep them within what the boost converter,
// the battery switch and a plain USB port can give.
static constexpr int kMaxMilliamps = 400;

void Lights::begin() {
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << kLedEnable;
  io.mode = GPIO_MODE_OUTPUT;
  ESP_ERROR_CHECK(gpio_config(&io));
  gpio_set_level(kLedEnable, 0);

  spi_bus_config_t bus = {};
  bus.mosi_io_num = kLedData;
  bus.miso_io_num = bus.sclk_io_num = bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = kBufBytes;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = 3200000;
  dev.spics_io_num = -1;
  dev.queue_size = 1;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi_));
  buf_ = static_cast<uint8_t*>(heap_caps_calloc(1, kBufBytes, MALLOC_CAP_DMA));
  ESP_ERROR_CHECK(buf_ ? ESP_OK : ESP_ERR_NO_MEM);
}

void Lights::power(bool on) {
  if (on == on_) return;
  on_ = on;
  gpio_set_level(kLedEnable, on);
  if (on) vTaskDelay(pdMS_TO_TICKS(15));  // let the 5 V rail and the lights start
}

void Lights::show(const rtp::Canvas& c, int brightness) {
  static constexpr int kLevel[] = {14, 45, 110, 210};
  // Refreshing now and then repairs a light that caught a glitch.
  if (on_ && brightness == lastBrightness_ && std::equal(last_, last_ + kStars, c.px) && millis() - sentAt_ < 200) return;
  std::copy(c.px, c.px + kStars, last_);
  lastBrightness_ = brightness;
  sentAt_ = millis();
  int level = kLevel[brightness & 3];

  uint8_t out[kStars][4];
  int microamps = 0;
  for (int i = 0; i < kStars; i++) {
    // Round up, so that faint stars do not vanish at night brightness.
    auto s = [level](int v) { return static_cast<uint8_t>((v * level + 254) / 255); };
    const Color& p = c.px[i];
    out[i][0] = s(p.g), out[i][1] = s(p.r), out[i][2] = s(p.b), out[i][3] = s(p.w);
    // About 12 mA per color and 18 mA for white at full, a little more than the part's data suggests.
    microamps += 1000 + (out[i][0] + out[i][1] + out[i][2]) * 47 + out[i][3] * 71;
  }
  if (microamps > kMaxMilliamps * 1000)
    for (auto& px : out)
      for (auto& v : px) v = static_cast<uint8_t>(v * static_cast<int64_t>(kMaxMilliamps * 1000) / microamps);

  uint8_t* p = buf_ + kResetBytes;
  for (auto& px : out)
    for (uint8_t v : px)
      for (int b = 6; b >= 0; b -= 2) *p++ = static_cast<uint8_t>((v >> b & 2 ? 0xC0 : 0x80) | (v >> b & 1 ? 0x0C : 0x08));
  power(true);
  spi_transaction_t t = {};
  t.length = kBufBytes * 8;
  t.tx_buffer = buf_;
  spi_device_transmit(spi_, &t);
}

void Lights::off() {
  power(false);
  lastBrightness_ = -1;
}

// ---------------------------------------------------------------- Buzzer

void Buzzer::begin() {
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE;
  t.duty_resolution = LEDC_TIMER_10_BIT;
  t.timer_num = LEDC_TIMER_0;
  t.freq_hz = 1000;
  t.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t c = {};
  c.gpio_num = kBuzzer;
  c.speed_mode = LEDC_LOW_SPEED_MODE;
  c.channel = LEDC_CHANNEL_0;
  c.timer_sel = LEDC_TIMER_0;
  ESP_ERROR_CHECK(ledc_channel_config(&c));
}

void Buzzer::set(uint16_t hz, int volume) {
  if (hz == hz_ && volume == volume_) return;
  hz_ = hz;
  volume_ = volume;
  // Shorter pulses are quieter. These want tuning by ear on the real buzzer.
  static constexpr uint32_t kDuty[] = {0, 16, 80, 512};
  uint32_t duty = hz ? kDuty[volume & 3] : 0;
  if (duty) ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, hz);
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

// ---------------------------------------------------------------- Battery

void Battery::begin() {
  gpio_config_t io = {};
  io.pin_bit_mask = 1ULL << kVbusSense;
  io.mode = GPIO_MODE_INPUT;
  ESP_ERROR_CHECK(gpio_config(&io));
  adc_oneshot_unit_init_cfg_t u = {};
  u.unit_id = ADC_UNIT_1;
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&u, &adc_));
  adc_oneshot_chan_cfg_t c = {};
  c.atten = ADC_ATTEN_DB_12;
  c.bitwidth = ADC_BITWIDTH_DEFAULT;
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_, kBatterySense, &c));
  adc_cali_curve_fitting_config_t k = {};
  k.unit_id = ADC_UNIT_1;
  k.chan = kBatterySense;
  k.atten = ADC_ATTEN_DB_12;
  k.bitwidth = ADC_BITWIDTH_DEFAULT;
  if (adc_cali_create_scheme_curve_fitting(&k, &cali_) != ESP_OK) cali_ = nullptr;
}

rtp::Power Battery::read() {
  uint32_t now = millis();
  p_.usb = gpio_get_level(kVbusSense);
  if (smooth_ && now - readAt_ < 500) return p_;
  readAt_ = now;
  int sum = 0, n = 0;
  for (int i = 0; i < 8; i++) {
    int raw = 0, mv = 0;
    if (adc_oneshot_read(adc_, kBatterySense, &raw) != ESP_OK) continue;
    if (!cali_ || adc_cali_raw_to_voltage(cali_, raw, &mv) != ESP_OK) mv = raw * 2500 / 4095;
    sum += mv, n++;
  }
  if (!n) return p_;
  int mv = sum / n * 2;
  smooth_ = smooth_ ? (smooth_ * 7 + mv) / 8 : mv;
  p_.batteryMv = static_cast<uint16_t>(smooth_);
  return p_;
}

// ---------------------------------------------------------------- Buttons and sleep

void beginButtons() {
  gpio_config_t io = {};
  for (auto b : kButtons) io.pin_bit_mask |= 1ULL << b;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  ESP_ERROR_CHECK(gpio_config(&io));
  for (auto b : kButtons) gpio_sleep_sel_dis(b);  // keep the pull-ups while asleep
}

rtp::Mask readButtons() {
  rtp::Mask m = 0;
  for (int i = 0; i < rtp::kHearts; i++)
    if (!gpio_get_level(kButtons[i])) m |= rtp::bit(i);
  return m;
}

// Light sleep rather than deep sleep: any heart can wake it, not only the middle three, and the
// game carries on where it was.
void sleepUntilPress() {
  while (readButtons()) vTaskDelay(pdMS_TO_TICKS(20));
  while (!readButtons()) {
    if (gpio_get_level(kVbusSense)) {
      // Charging: there is no battery to save, and staying up keeps the USB port usable.
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }
    for (auto b : kButtons) gpio_wakeup_enable(b, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable(kVbusSense, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    esp_light_sleep_start();
    for (auto b : kButtons) gpio_wakeup_disable(b);
    gpio_wakeup_disable(kVbusSense);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

}  // namespace board
