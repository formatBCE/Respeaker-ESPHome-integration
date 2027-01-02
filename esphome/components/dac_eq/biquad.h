#pragma once

// No ESPHome dependency, so a native compiler can test this file.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace esphome {
namespace dac_eq {

static constexpr float SAMPLE_RATE = 48000.0f;

// N0, N1, N2, D1, D2 of
//   H(z) = (N0 + 2 N1 z^-1 + N2 z^-2) / (1 - 2 D1 z^-1 - D2 z^-2)
// (AIC3204: SLAA557, 2.4.2.2; AIC3104: SLAS510G, 10.3.4.1). Each one must be in [-1, 1), so a filter must not boost.
using Biquad = std::array<double, 5>;

static constexpr Biquad FLAT = {1.0, 0.0, 0.0, 0.0, 0.0};

// These two filters are from the Audio EQ Cookbook.

// Second-order Butterworth high-pass.
inline Biquad high_pass(float frequency) {
  const double omega = 2.0 * M_PI * frequency / SAMPLE_RATE;
  const double alpha = std::sin(omega) * M_SQRT1_2;  // Q = 1 / sqrt(2)
  const double a0 = 1.0 + alpha;
  const double n = (1.0 + std::cos(omega)) / 2.0 / a0;
  return {n, -n, n, std::cos(omega) / a0, (alpha - 1.0) / a0};
}

// Peaking filter. gain_db must be 0 or less.
inline Biquad peak(float frequency, float gain_db, float q) {
  const double amplitude = std::pow(10.0, gain_db / 40.0);
  const double omega = 2.0 * M_PI * frequency / SAMPLE_RATE;
  const double alpha = std::sin(omega) / (2.0 * q);
  const double a0 = 1.0 + alpha / amplitude;
  const double n1 = -std::cos(omega) / a0;
  return {(1.0 + alpha * amplitude) / a0, n1, (1.0 - alpha * amplitude) / a0, -n1, (alpha / amplitude - 1.0) / a0};
}

// N0, N1, D1 of H(z) = (N0 + N1 z^-1) / (1 - D1 z^-1)
using FirstOrder = std::array<double, 3>;

// First-order Butterworth high-pass
inline FirstOrder first_order_high_pass(float frequency) {
  const double t = std::tan(M_PI * frequency / SAMPLE_RATE);
  const double n = 1.0 / (1.0 + t);
  return {n, -n, (1.0 - t) / (1.0 + t)};
}

// The AIC3204 stores 24 bits, the AIC3104 stores 16. 1.0 does not fit, so it
// becomes the largest value.
template<uint8_t BITS> int32_t to_fixed(double value) {
  constexpr int32_t one = 1 << (BITS - 1);
  return std::clamp<int32_t>(std::lround(value * one), -one, one - 1);
}

}  // namespace dac_eq
}  // namespace esphome
