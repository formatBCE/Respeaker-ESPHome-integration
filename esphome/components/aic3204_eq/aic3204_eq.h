#pragma once

#include "esphome/components/dac_eq/dac_eq.h"
#include "esphome/components/i2c/i2c.h"
#include "esphome/core/component.h"

namespace esphome {
namespace aic3204_eq {

// Live equalizer in the AIC3204 DAC: a high-pass and two peaking cuts. They are
// the three biquads of processing block PRB_P1, which the stock `aic3204`
// component selects. That component still owns the chip. This one writes only
// the coefficient pages, and both select their page before each access.
class AIC3204Eq : public Component, public i2c::I2CDevice, public dac_eq::DacEq {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  // After the reset in AIC3204::setup() (DATA), and before its power-up of the
  // DAC 2.5 s later.
  float get_setup_priority() const override { return setup_priority::DATA - 1.0f; }

 protected:
  void on_eq_change_() override { this->enable_loop(); }
  bool write_coefficients_();
  bool apply_();

  uint32_t next_apply_{0};
};

}  // namespace aic3204_eq
}  // namespace esphome
