#include "aic3104.h"

#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome {
namespace aic3104 {

static const char *const TAG = "aic3104";

// The XVF3800 configures the codec about 5 s after it boots, and it resets the
// codec again when it reboots on its own (after a DSP firmware update, for
// example). So the output gain and the equalizer wait for the first delay and
// are checked again every minute.
static const uint32_t AIC3104_SETTLE_MS = 5000;
static const uint32_t AIC3104_CHECK_INTERVAL_MS = 60000;
static const uint32_t AIC3104_RETRY_MS = 1000;

// Register 12, left and right DAC
static const uint8_t AIC3104_DAC_EFFECTS = 0x0A;
static const uint8_t AIC3104_DAC_DE_EMPHASIS = 0x05;
static const uint8_t AIC3104_DAC_FILTERS = AIC3104_DAC_EFFECTS | AIC3104_DAC_DE_EMPHASIS;

#define ERROR_CHECK(err, msg) \
  if (!(err)) { \
    ESP_LOGE(TAG, msg); \
    this->mark_failed(); \
    return; \
  }

void AIC3104::setup() {
  // do nothing
}

void AIC3104::loop() {
  if (!this->output_gain_enabled_ && !this->eq_dirty_ && !this->eq_active_) {
    // Nothing to do unless the output gain or the equalizer is in use. Their
    // entities may call the setters before or after this setup(), so the loop
    // stops itself here instead of in setup().
    this->disable_loop();
    return;
  }
  const uint32_t now = millis();
  if ((int32_t) (now - this->next_check_) < 0) {
    return;
  }
  this->next_check_ = now + AIC3104_CHECK_INTERVAL_MS;
  if (this->output_gain_enabled_) {
    this->apply_output_gain_();
  }
  if (!this->apply_eq_()) {
    ESP_LOGW(TAG, "Equalizer update failed, retrying");
    this->eq_dirty_ = true;
    this->next_check_ = now + AIC3104_RETRY_MS;
  }
}

void AIC3104::dump_config() {
  ESP_LOGCONFIG(TAG, "AIC3104:");
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  Equalizer: %s, high-pass %.0f Hz", ONOFF(this->eq_enabled_), this->high_pass_);
  for (const auto &band : this->bands_) {
    ESP_LOGCONFIG(TAG, "  Band: %.0f Hz, %.1f dB, Q %.1f", band.frequency, band.gain_db, band.q);
  }

  if (this->is_failed()) {
    ESP_LOGE(TAG, ESP_LOG_MSG_COMM_FAIL);
  }
}

bool AIC3104::set_mute_off() {
  this->is_muted_ = false;
  return this->write_mute_();
}

bool AIC3104::set_mute_on() {
  this->is_muted_ = true;
  return this->write_mute_();
}

bool AIC3104::set_volume(float volume) {
  this->volume_ = clamp<float>(volume, 0.0, 1.0);
  ESP_LOGD(TAG, "AIC3104 set_volume called: %.2f", this->volume_);
  bool result = this->write_volume_();
  ESP_LOGD(TAG, "AIC3104 write_volume result: %s", result ? "SUCCESS" : "FAILED");
  return result;
}

bool AIC3104::is_muted() { return this->is_muted_; }

float AIC3104::volume() { return this->volume_; }

bool AIC3104::write_mute_() {
  // XVF3800/AIC3104 mute control - setting volume to maximum attenuation
  uint8_t mute_value = this->is_muted_ ? 0x80 : ((1.0f - this->volume_) * 0x80);
  
  if (!this->write_byte(AIC3104_PAGE_CTRL, 0x00) || 
      !this->write_byte(AIC3104_LEFT_DAC_VOLUME, mute_value) ||
      !this->write_byte(AIC3104_RIGHT_DAC_VOLUME, mute_value)) {
    ESP_LOGE(TAG, "Writing mute failed");
    return false;
  }
  
  ESP_LOGVV(TAG, "Mute %s (volume=0x%.2x)", this->is_muted_ ? "ON" : "OFF", mute_value);
  return true;
}

bool AIC3104::write_volume_() {
  ESP_LOGD(TAG, "write_volume_() called - volume: %.2f", this->volume_);
  
  if (!this->write_byte(AIC3104_PAGE_CTRL, 0x00)) {
    ESP_LOGE(TAG, "Failed to set page 0");
    return false;
  }
  
  // Map volume 0.0-1.0 to DAC range 0x80-0x00 (inverted)
  // 0x00 = 0dB (loudest), 0x7F = -63.5dB (quietest), 0x80 = mute
  uint8_t dac_val = (uint8_t)((1.0f - this->volume_) * 0x80);
  dac_val = clamp<uint8_t>(dac_val, 0x00, 0x80);
  
  ESP_LOGD(TAG, "Writing DAC volume: 0x%.2x (%.1fdB attenuation) to registers 0x2B/0x2C", 
           dac_val, -(float)dac_val);
  
  if (!this->write_byte(AIC3104_LEFT_DAC_VOLUME, dac_val) ||
      !this->write_byte(AIC3104_RIGHT_DAC_VOLUME, dac_val)) {
    ESP_LOGE(TAG, "Writing DAC volume failed");
    return false;
  }
  
  ESP_LOGD(TAG, "Volume %.1f%% → DAC: 0x%.2x (%.1fdB attenuation) - SUCCESS", 
           this->volume_ * 100.0f, dac_val, -(float)dac_val);
  
  return true;
}

void AIC3104::set_output_gain(uint8_t gain_db) {
  this->output_gain_ = gain_db;
  this->output_gain_enabled_ = true;
  this->schedule_check_();
}

void AIC3104::schedule_check_() {
  const uint32_t now = millis();
  this->next_check_ = now < AIC3104_SETTLE_MS ? AIC3104_SETTLE_MS : now;
  this->enable_loop();
}

void AIC3104::apply_output_gain_() {
  // The levels that XVF3800 firmware 1.0.9 sets after it resets the codec.
  // Check them again when the XVF3800 firmware changes. The two common-mode
  // outputs (HPLCOM, HPRCOM) stay muted and powered down, so they are not here.
  static const uint8_t level_regs[] = {AIC3104_HPLOUT_LEVEL, AIC3104_HPROUT_LEVEL, AIC3104_LEFT_LOP_LEVEL,
                                       AIC3104_RIGHT_LOP_LEVEL};
  static const uint8_t firmware_db = 3;

  if (!this->write_byte(AIC3104_PAGE_CTRL, 0x00)) {
    ESP_LOGW(TAG, "Failed to set page 0");
    return;
  }
  // D7-D4 of each output level register hold the gain in dB. D3-D0 hold the
  // mute, drive and power bits and a read-only status bit, so keep them.
  // The write is skipped when the value is already right, so a normal
  // check only reads.
  for (uint8_t reg : level_regs) {
    uint8_t old_value;
    if (!this->read_byte(reg, &old_value)) {
      ESP_LOGW(TAG, "Reading output level 0x%02X failed", reg);
      continue;
    }
    const uint8_t level = std::min<uint8_t>(firmware_db + this->output_gain_, 9);
    uint8_t new_value = (old_value & 0x0F) | (level << 4);
    if (new_value == old_value) {
      continue;
    }
    if (!this->write_byte(reg, new_value)) {
      ESP_LOGW(TAG, "Writing output level 0x%02X failed", reg);
      continue;
    }
    ESP_LOGI(TAG, "Output level 0x%02X: 0x%02X -> 0x%02X (%u dB, +%u dB gain)", reg, old_value,
             new_value, level, this->output_gain_);
  }
}

bool AIC3104::apply_eq_() {
  using namespace dac_eq;

  uint8_t filters = 0;
  if (this->eq_enabled_) {
    if (this->high_pass_ > 0.0f) {
      filters |= AIC3104_DAC_DE_EMPHASIS;
    }
    for (const auto &band : this->bands_) {
      if (band.gain_db < 0.0f) {
        filters |= AIC3104_DAC_EFFECTS;
      }
    }
  }
  if (filters == 0 && !this->eq_active_) {
    // Not in use, so leave the register as the XVF3800 firmware set it
    this->eq_dirty_ = false;
    return true;
  }

  uint8_t control;
  if (!this->write_byte(AIC3104_PAGE_CTRL, 0x00) || !this->read_byte(AIC3104_DIGITAL_FILTER, &control)) {
    return false;
  }
  // A codec reset turns the filters off and clears their coefficients
  if (!this->eq_dirty_ && (control & AIC3104_DAC_FILTERS) == filters) {
    return true;
  }
  control &= ~AIC3104_DAC_FILTERS;

  // One channel: N0 N1 N2 N3 N4 N5 D1 D2 D4 D5 of the biquads, then N0 N1 D1 of
  // the de-emphasis filter. 16 bits each, high byte first.
  const Biquad a = this->bands_[0].filter();
  const Biquad b = this->bands_[1].filter();
  const FirstOrder h = first_order_high_pass(this->high_pass_);
  const double channel[] = {a[0], a[1], a[2], b[0], b[1], b[2], a[3], a[4], b[3], b[4], h[0], h[1], h[2]};
  uint8_t data[2 * sizeof(channel) / sizeof(channel[0]) * 2];
  uint8_t *out = data;
  for (uint8_t i = 0; i < 2; i++) {
    for (double value : channel) {
      const int32_t fixed = to_fixed<16>(value);
      *out++ = fixed >> 8;
      *out++ = fixed;
    }
  }

  // The filters must be off while the coefficients change: a partial set can be
  // unstable. Go back to page 0 also after a failed write.
  this->eq_active_ = true;
  if (!this->write_byte(AIC3104_DIGITAL_FILTER, control)) {
    return false;
  }
  const bool written = this->write_byte(AIC3104_PAGE_CTRL, 0x01) &&
                       this->write_bytes(AIC3104_EQ_COEFFICIENTS, data, sizeof(data));
  if (!this->write_byte(AIC3104_PAGE_CTRL, 0x00) || !written ||
      !this->write_byte(AIC3104_DIGITAL_FILTER, control | filters)) {
    return false;
  }
  this->eq_active_ = filters != 0;
  this->eq_dirty_ = false;
  ESP_LOGD(TAG, "Equalizer updated");
  return true;
}

}  // namespace aic3104
}  // namespace esphome
