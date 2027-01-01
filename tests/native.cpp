#include "control.h"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
using namespace chip;
namespace {
void envelope_tests() {
  Settings s{24, 12, .5, 12};
  for (int depth = 2; depth <= 32; ++depth) {
    Voice v;
    uint32_t prev = 0;
    for (int half = 0; half <= 48; ++half) {
      auto level = v.update(half, true, s, depth, 2);
      assert(level.code >= prev);
      if (depth == 2)
        assert(level.dac() ==
               1365 * ((half >= 8) + (half >= 24) + (half >= 40)));
      prev = level.code;
    }
    assert(prev == ((uint64_t{1} << depth) - 1));
  }
  for (double sustain : {0., .5, 1.}) {
    Voice v;
    s.sustain = sustain;
    v.update(0, true, s, 32, 1);
    assert(v.update(36, true, {1, 1, 1, 1}, 32, 1).dac() ==
           quantize(sustain, 32).dac());
  }
  s.sustain = .5;
  Voice v;
  v.update(0, true, s, 32, 1);
  assert(v.update(4, false, s, 2, 1).dac() == 1365);
  assert(v.update(10, true, s, 32, 1).dac() == 683);
  assert(v.update(34, true, s, 32, 1).dac() == 4095);
  assert(v.update(40, false, s, 32, 1).dac() == 3071);
  assert(v.update(100, false, s, 2, 1).dac() == 0);
}
void clock_tests() {
  for (double bpm : {30., 60., 120., 300.}) {
    Clock clock;
    uint32_t origin = UINT32_MAX - 5000, now = origin;
    clock.byte(0xf8, now);
    for (int i = 1; i < 100; ++i) {
      now = origin + uint32_t(std::ceil(i * 2500000. / bpm / 1280) * 1280);
      for (int b : {0x90, 0xfa, 0x40, 0xfc})
        clock.byte(b, now);
      clock.byte(0xf8, now);
      assert(clock.external == (i >= 3));
    }
    double rate = clock.bpm();
    assert(std::abs(2500000. / rate - 2500000. / bpm) <= 1280);
    clock.byte(0xf8, now);
    clock.advance(now + 499999);
    assert(clock.external);
    clock.advance(now + 500000);
    assert(!clock.external && clock.bpm() == rate);
    for (int i = 0; i <= 3; ++i)
      clock.byte(0xf8, now + 600000 + i * 41667);
    assert(clock.external && std::abs(clock.bpm() - 60) < .01);
  }
  Timer timer;
  timer.raw = UINT32_MAX - 99;
  timer.frequency = 200000000;
  assert(timer.convert(0) == 0 && timer.convert(100) == 1);
  Queue<int, 16> q;
  for (int i = 0; i < 16; ++i)
    assert(q.push(i));
  assert(!q.push(17));
  unsigned end = q.end();
  int value;
  assert(q.pop(end, value) && value == 0 && q.push(17));
  for (int i = 1; i < 16; ++i)
    assert(q.pop(end, value) && value == i);
  assert(!q.pop(end, value) && q.pop(q.end(), value) && value == 17);
}
void control_tests() {
  for (int i = 0; i < 14; ++i) {
    Controls c;
    double k[4];
    std::fill(k, k + 4, (i + .5) / 14);
    auto s = c.sample(k, -50);
    constexpr int ticks[] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 36, 48, 72, 96, 192};
    assert(s.attack == ticks[i] && s.release == s.attack &&
           s.decay == s.attack && c.depth == 2);
    std::fill(k, k + 4, (i + 1.) / 14 + .005);
    for (int n = 0; n < 200; ++n)
      assert(c.sample(k, 2).attack == s.attack);
    assert(c.depth == 32);
    std::fill(k, k + 4, 2.);
    for (int n = 0; n < 300; ++n)
      s = c.sample(k, 0);
    assert(s.attack == 192);
  }
}
struct Fake {
  Panel p{{8.5 / 14, 6.5 / 14, .4, 6.5 / 14}, {}, 0};
  int codes[2]{};
  Panel read() const { return p; }
  void write(int i, int value) { codes[i] = value; }
};
void clock_boundaries() {
  Clock c;
  c.byte(0xf8, 0);
  c.byte(0xf8, 490000);
  c.advance(500000);
  uint32_t now = 490000;
  for (int i = 0; i < 3; ++i)
    c.byte(0xf8, now += 20833);
  assert(c.external);
  double last = c.bpm();
  c.byte(0xf8, now += 90000);
  c.byte(0xf8, now += 6400);
  c.byte(0xf8, now += 6400);
  assert(c.external && c.bpm() == last);
  c.byte(0xf8, now += 9600);
  assert(c.bpm() == 300);
  uint32_t valid = now;
  for (int n = 1; n <= 5; ++n)
    c.byte(0xf8, valid + n * 100000);
  assert(!c.external && c.bpm() == 300);
  for (double target : {30., 300.}) {
    c.reset();
    c.byte(0xf8, now);
    for (int i = 0; i < 12; ++i) {
      auto delta = uint32_t(2500000. / target + .5) + (i % 2 ? 1300 : -1300);
      c.byte(0xf8, now += delta);
      if (i >= 2)
        assert(c.external && c.bpm() >= 30 && c.bpm() <= 300);
    }
  }
  Engine e;
  Queue<uint32_t, 16> pulses;
  Timer timer;
  timer.frequency = 1000000;
  for (unsigned i = 0; i < 4; ++i)
    pulses.push(i * 20833);
  e.receive(pulses, pulses.end(), false, timer);
  assert(e.clock.external);
  for (unsigned i = 4; i < 20; ++i)
    assert(pulses.push(i * 20833));
  bool lost = !pulses.push(20 * 20833);
  assert(lost);
  e.receive(pulses, pulses.end(), lost, timer);
  for (unsigned i = 21; i < 25; ++i) {
    pulses.push(i * 20833);
    e.receive(pulses, pulses.end(), false, timer);
    assert(e.clock.external == (i == 24));
  }
}
void scope_boundaries() {
  Scope scope;
  Column c;
  c.ext = true;
  c.bpm = 300;
  c.hz = 120;
  c.sample(0, 0);
  c.sample(1, 4095);
  for (int i = 0; i < 122; ++i) {
    c.seq = i;
    scope.push(c);
  }
  c.seq += 2;
  c.sample(0, 4095);
  scope.push(c);
  Frame f = scope.render(), expected_header;
  expected_header.text(0, 0, "32b EXT 300BPM 120Hz");
  assert(std::memcmp(f.rows, expected_header.rows, 10 * 16) == 0);
  for (int x = 8; x < 128; ++x)
    for (int y = 10; y < 64; ++y) {
      bool signal =
          x != 126 && (y == 36 || y == 39 || (x == 127 && y >= 12 && y <= 36));
      assert(bool(f.rows[y][x / 8] & (128 >> (x % 8))) == signal);
    }
}
void tempo_changes_during_attack() {
  Engine engine;
  Fake io;
  io.p.gate[0] = true;
  Queue<uint32_t, 16> pulses;
  Timer timer;
  timer.frequency = 1000000;
  engine.update(io, 0);
  auto pulse = [&](uint32_t stamp) {
    assert(pulses.push(stamp));
    engine.receive(pulses, pulses.end(), false, timer);
    engine.update(io, stamp);
  };
  for (int i = 0; i < 4; ++i)
    pulse(100000 + i * 41667);
  assert(io.codes[0] == 1843);
  // The old tempo contributes the first 225001 us, then two slow intervals
  // precede the faster median. Continue through the attack/decay boundary.
  engine.update(io, 240000);
  assert(io.codes[0] ==
         quantize((225001. * 48 / 1000000 + 14999. / 41667) / 24, 32).dac());
  pulse(250001);
  pulse(275001);
  double ticks = 225001. * 48 / 1000000 + 50000. / 41667;
  assert(io.codes[0] == quantize(ticks / 24, 32).dac());
  engine.update(io, 475001);
  assert(io.codes[0] == quantize((ticks + 8) / 24, 32).dac());
  engine.update(io, 625001);
  assert(io.codes[0] == quantize(1 - .6 * (ticks + 14 - 24) / 12, 32).dac());
}
void gate_sequences() {
  for (unsigned origin : {197000u, 1000001u, 4000000000u}) {
    Engine e;
    Fake io;
    io.p.turn = -30;
    io.p.gate[0] = io.p.gate[1] = true;
    e.update(io, origin);
    io.p.turn = 0;
    e.update(io, origin + 12345);
    io.p.gate[0] = false;
    e.update(io, origin + 250000);
    assert(io.codes[0] == 2730 && io.codes[1] == 2730);
    e.update(io, origin + 500000);
    assert(io.codes[0] == 0 && io.codes[1] == 4095);
  }
  Engine e;
  Fake io;
  io.p.gate[0] = true;
  e.update(io, 0);
  io.p.gate[0] = false;
  e.update(io, 1000);
  assert(io.codes[0] > 0 && io.codes[1] == 0);
  io.p.knobs[2] = 1;
  for (int ms = 2; ms < 1000; ++ms)
    e.update(io, ms * 1000);
  io.p.gate[1] = true;
  e.update(io, 1000000);
  io.p.knobs[2] = 0;
  for (int ms = 1001; ms < 2000; ++ms)
    e.update(io, ms * 1000);
  io.p.gate[0] = true;
  e.update(io, 2000000);
  io.p.turn = -30;
  e.update(io, 2125000);
  assert(io.codes[0] == 1365 && io.codes[1] == 4095);
  io.p.turn = 30;
  e.update(io, 2250000);
  assert(io.codes[0] == 2048 && io.codes[1] == 4095);
  e.update(io, 3000000);
  assert(io.codes[0] == 0 && io.codes[1] == 4095);
  Controls controls;
  double knobs[4] = {.51, .51, .51, .51};
  auto initial = controls.sample(knobs, 0);
  std::fill(knobs, knobs + 4, .495);
  for (int i = 0; i < 300; ++i)
    assert(controls.sample(knobs, 0).attack == initial.attack);
}

void trace(int depth, bool save) {
  Engine engine;
  Fake io;
  Scope scope;
  std::string suffix = std::to_string(depth);
  std::ofstream csv;
  if (save) {
    csv.open("evidence/envelope-" + suffix + ".csv");
    csv << "ms,cv1,cv2\n";
  }
  for (int ms = 0; ms < 1200; ++ms) {
    io.p.turn = ms == 0 ? depth - 32 : 0;
    io.p.gate[0] = ms >= 50 && ms < 850;
    io.p.gate[1] = ms >= 380 && ms < 630;
    engine.update(io, ms * 1000);
    if (ms < 380)
      assert(io.codes[1] == 0);
    if (ms == 550)
      assert(io.codes[0] == 4095 && io.codes[1] > 0);
    if (save)
      csv << ms << ',' << io.codes[0] << ',' << io.codes[1] << '\n';
    Column c;
    if (engine.columns.pop(engine.columns.end(), c))
      scope.push(c);
  }
  Frame f = scope.render();
  assert(f.rows[36][1] && f.rows[63][1]);
  if (save) {
    std::ofstream pbm("build/oled-" + suffix + ".pbm", std::ios::binary);
    pbm << "P4\n128 64\n";
    pbm.write(reinterpret_cast<const char *>(f.rows), sizeof f.rows);
  }
}
void benchmark(int depth) {
  using Clock = std::chrono::steady_clock;
  Engine engine;
  Fake io;
  std::vector<double> samples;
  volatile int checksum = 0;
  for (int i = 0; i < 10000; ++i) {
    io.p.turn = i == 0 ? depth - 32 : 0;
    io.p.gate[0] = i % 700 < 450;
    io.p.gate[1] = i % 800 < 550;
    auto start = Clock::now();
    engine.update(io, i * 1000);
    checksum += io.codes[0] + io.codes[1];
    samples.push_back(
        std::chrono::duration<double, std::nano>(Clock::now() - start).count());
  }
  std::sort(samples.begin(), samples.end());
  std::cout << depth << " bits median " << samples[5000] << " ns, worst "
            << samples.back() << " ns\n";
}
} // namespace
int main(int argc, char **argv) {
  clock_boundaries();
  scope_boundaries();
  gate_sequences();
  tempo_changes_during_attack();
  envelope_tests();
  clock_tests();
  control_tests();
  for (int d : {2, 32}) {
    trace(d, argc > 1 && std::string(argv[1]) == "evidence");
    if (argc > 1 && std::string(argv[1]) == "bench")
      benchmark(d);
  }
  std::cout << "Native checks passed\n";
}
