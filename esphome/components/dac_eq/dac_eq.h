#pragma once

#include "biquad.h"

namespace esphome {
namespace dac_eq {

static constexpr uint8_t BAND_COUNT = 2;

// The settings of a speaker equalizer: a high-pass and two peaking cuts. A DAC
// driver inherits this and writes the filters to its chip.
class DacEq {
 public:
  void set_eq_enabled(bool enabled) { this->update_(this->eq_enabled_, enabled); }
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

    Biquad filter() const { return this->gain_db < 0.0f ? peak(this->frequency, this->gain_db, this->q) : FLAT; }
  };

  // Called after each change of a setting
  virtual void on_eq_change_() = 0;

  template<typename T> void update_(T &field, T value) {
    if (field == value)
      return;
    field = value;
    this->eq_dirty_ = true;
    this->on_eq_change_();
  }

  Band bands_[BAND_COUNT];
  float high_pass_{0.0f};
  bool eq_enabled_{false};
  bool eq_dirty_{false};
};

}  // namespace dac_eq
}  // namespace esphome
