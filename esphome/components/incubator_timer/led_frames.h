#pragma once

#include <algorithm>
#include <cstdint>

// What the LEDs of a Voice Incubator satellite show, the same on every device. The device packages scale the colors to
// their own brightness and write them.

namespace esphome::incubator_timer {

/// The app sends 6 timers at most
static constexpr int MAX_TIMERS = 6;

/// The running timers of the app's timer_progress event, soonest first
struct Timers {
  int count{0};
  float left[MAX_TIMERS]{};  ///< seconds left when the event came
  int color[MAX_TIMERS]{};   ///< 0xRRGGBB; -1 = the color of the ring
  float scale{1.0f};         ///< seconds that the full ring stands for
};

/// A short signal over what the LEDs show
enum Notice : uint8_t {
  NOTICE_NONE,
  NOTICE_DONE,       ///< at night: the command was done
  NOTICE_FAILED,     ///< at night: the command was not done
  NOTICE_ELSEWHERE,  ///< another satellite answers
};

inline uint32_t notice_duration(Notice notice) {
  switch (notice) {
    case NOTICE_DONE:
      return 1000;
    case NOTICE_FAILED:
      return 600;
    case NOTICE_ELSEWHERE:
      return 400;
    default:
      return 0;
  }
}

/// A 0xRRGGBB color at a level from 0 to 1
inline uint32_t scale_rgb(uint32_t rgb, float level) {
  level = std::clamp(level, 0.0f, 1.0f);
  const auto channel = [&](int shift) { return uint32_t(((rgb >> shift) & 0xFF) * level) << shift; };
  return channel(16) | channel(8) | channel(0);
}

/// The color of a notice after elapsed_ms: one slow green pulse, two quick red blinks, or a steady ring_rgb
inline uint32_t notice_rgb(Notice notice, uint32_t elapsed_ms, uint32_t ring_rgb) {
  if (elapsed_ms >= notice_duration(notice))
    return 0;
  switch (notice) {
    case NOTICE_DONE:
      return scale_rgb(0x00FF40, elapsed_ms < 400 ? elapsed_ms / 400.0f : 1.0f - (elapsed_ms - 400) / 600.0f);
    case NOTICE_FAILED:
      return elapsed_ms < 150 || (elapsed_ms >= 300 && elapsed_ms < 450) ? 0xFF0000 : 0;
    default:
      return ring_rgb;
  }
}

/// Draws the timers on a ring of num_leds, as the Voice PE does. The full ring is the longest timer. The sooner ones lie
/// on top, each at least one LED longer than the one before. Only the last LED of the longest one fades. A slightly
/// dimmer LED steps once a second through the soonest one. one_color ignores the colors of the timers.
inline void draw_timers(uint32_t *leds, int num_leds, const Timers &timers, float elapsed_s, uint32_t ring_rgb,
                        bool one_color) {
  std::fill_n(leds, num_leds, 0);
  const int count = std::clamp(timers.count, 0, MAX_TIMERS);
  if (count == 0)
    return;
  float ends[MAX_TIMERS];
  float before = 0.0f;
  for (int k = 0; k < count; k++) {
    const float share = std::max(timers.left[k] - elapsed_s, 0.0f) / std::max(timers.scale, 1.0f);
    before = ends[k] = std::clamp(num_leds * share, std::min(before + 1.0f, float(num_leds)), float(num_leds));
  }
  for (int k = count - 1; k >= 0; k--) {
    const uint32_t rgb = one_color || timers.color[k] < 0 ? ring_rgb : timers.color[k];
    for (int i = 0; i < num_leds && i < ends[k]; i++) {
      const float cover = std::min(ends[k] - i, 1.0f);
      if (k == count - 1) {
        leds[i] = scale_rgb(rgb, cover);
      } else if (cover >= 0.5f) {
        leds[i] = rgb;
      }
    }
  }
  const int step = int(elapsed_s) % num_leds;
  if (step + 1 < ends[0])
    leds[step] = scale_rgb(leds[step], 0.9f);
}

}  // namespace esphome::incubator_timer
