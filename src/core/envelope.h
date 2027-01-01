#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace chip {
inline double unit(double x) { return std::max(0., std::min(1., x)); }
struct Level {
  uint32_t code;
  uint64_t maximum;
  uint16_t dac() const {
    return (code * uint64_t{4095} + maximum / 2) / maximum;
  }
  double normalized() const { return double(code) / maximum; }
};
inline Level quantize(double x, int depth) {
  const auto maximum = (uint64_t{1} << depth) - 1;
  return {uint32_t(unit(x) * maximum + .5), maximum};
}
struct Settings {
  double attack, decay, sustain, release;
};
class Controls {
  double smooth[4]{};
  int bin[4]{};
  bool primed = false;

public:
  int depth = 32;
  Settings sample(const double raw[4], int turn) {
    constexpr int durations[] = {1,  2,  3,  4,  6,  8,  12,
                                 16, 24, 36, 48, 72, 96, 192};
    for (int i = 0; i < 4; ++i) {
      const double x = unit(raw[i]);
      smooth[i] = primed ? smooth[i] + .095162582 * (x - smooth[i]) : x;
      if (!primed || smooth[i] < bin[i] / 14. - .01 ||
          smooth[i] >= (bin[i] + 1) / 14. + .01)
        bin[i] = std::min(13, int(smooth[i] * 14));
    }
    primed = true;
    depth = std::max(2, std::min(32, depth + turn));
    return {double(durations[bin[0]]), double(durations[bin[1]]), smooth[2],
            double(durations[bin[3]])};
  }
};
class Voice {
  enum Stage { idle, attack, decay, sustain, release } stage = idle;
  Settings note{};
  double start = 0;
  uint32_t span_start = 0;
  double previous_ticks = 0;
  bool high = false;
  double elapsed(uint32_t now, double period) const {
    return previous_ticks + uint32_t(now - span_start) / period;
  }
  double amplitude(double ticks) {
    if (stage == attack || stage == decay) {
      if (ticks < note.attack)
        return start + (1 - start) * ticks / note.attack;
      stage = decay;
      ticks -= note.attack;
      if (ticks < note.decay)
        return 1 + (note.sustain - 1) * ticks / note.decay;
      stage = sustain;
    }
    if (stage == sustain)
      return note.sustain;
    if (stage == release && ticks < note.release)
      return start * (1 - ticks / note.release);
    stage = idle;
    return 0;
  }

public:
  void close_span(uint32_t now, double old_period) {
    previous_ticks = elapsed(now, old_period);
    span_start = now;
  }
  Level update(uint32_t now, bool gate, Settings panel, int depth,
               double period) {
    auto level = quantize(amplitude(elapsed(now, period)), depth);
    if (gate != high) {
      high = gate;
      span_start = now;
      previous_ticks = 0;
      start = level.normalized();
      if (gate)
        note = panel;
      stage = gate ? attack : release;
    }
    return level;
  }
};
class Clock {
  uint32_t origin = 0, pulse = 0, valid = 0, intervals[3]{};
  unsigned count = 0, index = 0;
  bool seeded = false;
  double base = 0, period = 2500000. / 120;

public:
  bool external = false;
  double tick_period() const { return period; }
  double bpm() const { return 2500000. / period; }
  double phase(uint32_t now) const {
    return base + uint32_t(now - origin) / period;
  }
  void reset() {
    seeded = external = false;
    count = index = 0;
  }
  void advance(uint32_t now) {
    if (seeded && now - (external ? valid : pulse) >= 500000)
      reset();
    if (now - origin >= 1000000000) {
      base = phase(now);
      origin = now;
    }
  }
  void byte(uint8_t b, uint32_t now) {
    advance(now);
    if (b != 0xf8)
      return;
    if (!seeded) {
      seeded = true;
      valid = pulse = now;
      return;
    }
    uint32_t delta = now - pulse;
    pulse = now;
    if (delta < 5500 || delta > 86500) {
      count = index = 0;
      return;
    }
    valid = now;
    intervals[index] = delta;
    index = (index + 1) % 3;
    if (count < 3)
      ++count;
    if (count == 3) {
      auto a = intervals[0], c = intervals[1], d = intervals[2];
      double median = std::max(std::min(a, c), std::min(std::max(a, c), d));
      double next = std::max(2500000. / 300, std::min(2500000. / 30, median));
      if (next != period) {
        base = phase(now);
        origin = now;
        period = next;
      }
      external = true;
    }
  }
};
} // namespace chip
