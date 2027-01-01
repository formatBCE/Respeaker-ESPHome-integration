#include "aic3204_eq.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome {
namespace aic3204_eq {

static const char *const TAG = "aic3204_eq";

// TLV320AIC3204 Application Reference Guide (SLAA557), 2.4.2.2 and 2.4.5.3
static constexpr uint8_t REG_PAGE = 0x00;
static constexpr uint8_t PAGE_LEFT = 44;
static constexpr uint8_t PAGE_RIGHT = 45;
static constexpr uint8_t REG_LEFT_BIQUAD_A = 12;
static constexpr uint8_t REG_RIGHT_BIQUAD_A = 20;
static constexpr uint8_t REG_ADAPTIVE = 1;  // On page 44
static constexpr uint8_t ADAPTIVE_ENABLE = 0x04;
static constexpr uint8_t ADAPTIVE_SWITCH = 0x01;

// The stock component powers the DAC up 2.5 s after its setup
static constexpr uint32_t POWER_UP_MS = 3000;
static constexpr uint32_t RETRY_MS = 1000;

void AIC3204Eq::setup() {
  // The DAC is off, so this fills buffer A, with which the DAC starts. Adaptive
  // mode must be on before the power-up: without it a running DAC locks the
  // coefficients.
  if (!this->write_coefficients_() || !this->write_byte(REG_PAGE, PAGE_LEFT) ||
      !this->write_byte(REG_ADAPTIVE, ADAPTIVE_ENABLE)) {
    this->mark_failed();
    return;
  }
  this->dirty_ = false;
  this->next_apply_ = millis() + POWER_UP_MS;
}

void AIC3204Eq::loop() {
  if (!this->dirty_) {
    this->disable_loop();
    return;
  }
  const uint32_t now = millis();
  if ((int32_t) (now - this->next_apply_) < 0)
    return;
  if (this->apply_()) {
    this->dirty_ = false;
    this->status_clear_warning();
    ESP_LOGD(TAG, "Equalizer updated");
  } else {
    this->next_apply_ = now + RETRY_MS;
    this->status_set_warning();
    ESP_LOGW(TAG, "Update failed, retrying");
  }
}

void AIC3204Eq::dump_config() {
  ESP_LOGCONFIG(TAG, "AIC3204 equalizer: %s", ONOFF(this->enabled_));
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  High-pass: %.0f Hz", this->high_pass_);
  for (const auto &band : this->bands_) {
    ESP_LOGCONFIG(TAG, "  Band: %.0f Hz, %.1f dB, Q %.1f", band.frequency, band.gain_db, band.q);
  }
  if (this->is_failed()) {
    ESP_LOGE(TAG, ESP_LOG_MSG_COMM_FAIL);
  }
}

bool AIC3204Eq::apply_() {
  // While the DAC runs, writes go to the buffer that it does not use. Writing
  // the register without the switch bit first cancels a switch that still waits
  // for the audio clock, so the buffers cannot change during the write.
  return this->write_byte(REG_PAGE, PAGE_LEFT) && this->write_byte(REG_ADAPTIVE, ADAPTIVE_ENABLE) &&
         this->write_coefficients_() && this->write_byte(REG_PAGE, PAGE_LEFT) &&
         this->write_byte(REG_ADAPTIVE, ADAPTIVE_ENABLE | ADAPTIVE_SWITCH);
}

bool AIC3204Eq::write_coefficients_() {
  Biquad filters[1 + BAND_COUNT] = {FLAT, FLAT, FLAT};
  if (this->enabled_) {
    if (this->high_pass_ > 0.0f)
      filters[0] = high_pass(this->high_pass_);
    for (uint8_t i = 0; i < BAND_COUNT; i++) {
      const Band &band = this->bands_[i];
      if (band.gain_db < 0.0f)
        filters[1 + i] = peak(band.frequency, band.gain_db, band.q);
    }
  }

  // A coefficient has 3 bytes and takes 4 registers. The last one is reserved.
  uint8_t data[(1 + BAND_COUNT) * std::tuple_size<Biquad>::value * 4];
  uint8_t *out = data;
  for (const auto &filter : filters) {
    for (double value : filter) {
      const int32_t fixed = to_fixed(value);
      *out++ = fixed >> 16;
      *out++ = fixed >> 8;
      *out++ = fixed;
      *out++ = 0;
    }
  }
  return this->write_byte(REG_PAGE, PAGE_LEFT) && this->write_bytes(REG_LEFT_BIQUAD_A, data, sizeof(data) - 1) &&
         this->write_byte(REG_PAGE, PAGE_RIGHT) && this->write_bytes(REG_RIGHT_BIQUAD_A, data, sizeof(data) - 1);
}

}  // namespace aic3204_eq
}  // namespace esphome
