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
      auto level = v.update(half * .5, true, s, depth);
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
    v.update(0, true, s, 32);
    assert(v.update(36, true, {1, 1, 1, 1}, 32).dac() ==
           quantize(sustain, 32).dac());
  }
  Voice v;
  v.update(0, true, s, 32);
  assert(v.update(4, false, s, 2).dac() == 1365);
  assert(v.update(10, true, s, 32).dac() == 683);
  assert(v.update(34, true, s, 32).dac() == 4095);
  assert(v.update(40, false, s, 32).dac() == 4095);
  assert(v.update(100, false, s, 2).dac() == 0);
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
      double before = clock.phase(now);
      clock.byte(0xf8, now);
      assert(clock.phase(now) == before && clock.external == (i >= 3));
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
