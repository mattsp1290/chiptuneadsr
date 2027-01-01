#pragma once
#include "scope.h"
#include <atomic>
namespace chip {
template <typename T, unsigned N> class Queue {
  std::atomic<unsigned> head{0}, tail{0};
  T slots[N]{};

public:
  unsigned end() const { return head.load(std::memory_order_acquire); }
  bool push(T value) {
    unsigned h = end();
    if (h - tail.load(std::memory_order_acquire) == N)
      return false;
    slots[h % N] = value;
    head.store(h + 1, std::memory_order_release);
    return true;
  }
  bool pop(unsigned limit, T &value) {
    unsigned t = tail.load(std::memory_order_relaxed);
    if (t == limit)
      return false;
    value = slots[t % N];
    tail.store(t + 1, std::memory_order_release);
    return true;
  }
};
struct Timer {
  uint32_t raw = 0, us = 0, fraction = 0, frequency = 1;
  uint32_t convert(uint32_t stamp) {
    uint64_t scaled = uint64_t(stamp - raw) * 1000000 + fraction;
    us += scaled / frequency;
    fraction = scaled % frequency;
    raw = stamp;
    return us;
  }
};
struct Panel {
  double knobs[4];
  bool gate[2];
  int turn;
};
class Engine {
  Controls controls;
  Voice voices[2];
  unsigned samples = 0;
  uint32_t sequence = 0;
  Column column;

public:
  Clock clock;
  Queue<Column, 16> columns;
  void receive(Queue<uint32_t, 16> &pulses, unsigned end, bool lost,
               Timer &timer) {
    if (lost)
      clock.reset();
    uint32_t pulse;
    while (pulses.pop(end, pulse)) {
      if (lost)
        continue;
      auto now = timer.convert(pulse);
      double old_period = clock.tick_period();
      clock.byte(0xf8, now);
      if (clock.tick_period() != old_period)
        for (auto &v : voices)
          v.close_span(now, old_period);
    }
  }
  template <class IO> void update(IO &io, uint32_t now) {
    clock.advance(now);
    Panel p = io.read();
    Settings settings = controls.sample(p.knobs, p.turn);
    for (int i = 0; i < 2; ++i) {
      auto code = voices[i]
                      .update(now, p.gate[i], settings, controls.depth,
                              clock.tick_period())
                      .dac();
      io.write(i, code);
      column.sample(i, code);
    }
    if (++samples == 10) {
      samples = 0;
      column.seq = sequence++;
      column.depth = controls.depth;
      column.ext = clock.external;
      column.bpm = int(clock.bpm() + .5);
      column.hz = int(clock.bpm() * .4 + .5);
      columns.push(column);
      column = Column{};
    }
  }
};
} // namespace chip
