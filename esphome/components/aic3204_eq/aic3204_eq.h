#pragma once

#include "biquad.h"

#include "esphome/components/i2c/i2c.h"
#include "esphome/core/component.h"

namespace esphome {
namespace aic3204_eq {

static constexpr uint8_t BAND_COUNT = 2;

// Live equalizer in the AIC3204 DAC: a high-pass and two peaking cuts. They are
// the three biquads of processing block PRB_P1, which the stock `aic3204`
// component selects. That component still owns the chip. This one writes only
// the coefficient pages, and both select their page before each access.
class AIC3204Eq : public Component, public i2c::I2CDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  // After the reset in AIC3204::setup() (DATA), and before its power-up of the
  // DAC 2.5 s later.
  float get_setup_priority() const override { return setup_priority::DATA - 1.0f; }

  void set_enabled(bool enabled) { this->update_(this->enabled_, enabled); }
  // 0 turns the high-pass off.
  void set_high_pass(float frequency) { this->update_(this->high_pass_, frequency); }
  void set_band_frequency(uint8_t band, float frequency) { this->update_(this->bands_[band].frequency, frequency); }
  void set_band_gain(uint8_t band, float gain_db) { this->update_(this->bands_[band].gain_db, gain_db); }
  void set_band_q(uint8_t band, float q) { this->update_(this->bands_[band].q, q); }

 protected:
  struct Band {
    float frequency{1000.0f};
    float gain_db{0.0f};
    float q{1.0f};
  };

  template<typename T> void update_(T &field, T value) {
    if (field == value)
      return;
    field = value;
    this->dirty_ = true;
    this->enable_loop();
  }
  bool write_coefficients_();
  bool apply_();

  Band bands_[BAND_COUNT];
  float high_pass_{0.0f};
  uint32_t next_apply_{0};
  bool enabled_{false};
  bool dirty_{false};
};

}  // namespace aic3204_eq
}  // namespace esphome
