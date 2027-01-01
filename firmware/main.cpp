#include "control.h"
#include "daisy_patch.h"
#include "util/scopedirqblocker.h"
using namespace daisy;
using namespace chip;

namespace {
DaisyPatch hw;
Engine engine;
Timer timer;
Scope scope;
Queue<uint32_t, 16> pulses;
std::atomic<bool> overflow{false};
struct PatchIo {
  Panel read() {
    Panel p{};
    for (int i = 0; i < 4; ++i)
      p.knobs[i] = hw.controls[i].Process();
    for (int i = 0; i < 2; ++i)
      p.gate[i] = hw.gate_input[i].State();
    hw.encoder.Debounce();
    p.turn = hw.encoder.Increment();
    return p;
  }
  void write(int i, uint16_t code) {
    hw.seed.dac.WriteValue(
        i ? DacHandle::Channel::TWO : DacHandle::Channel::ONE, code);
  }
  void present(const Frame &frame) {
    for (int y = 0; y < 64; ++y)
      for (int x = 0; x < 128; ++x)
        hw.display.DrawPixel(x, y, frame.rows[y][x / 8] & (128 >> (x % 8)));
    hw.display.Update();
  }
} io;
void realtime(MidiEvent &event) {
  ScopedIrqBlocker lock;
  if (event.srt_type == TimingClock && !pulses.push(System::GetTick()))
    overflow.store(true);
}
void control(AudioHandle::InputBuffer, AudioHandle::OutputBuffer out,
             size_t n) {
  unsigned end;
  uint32_t stamp;
  bool lost;
  {
    ScopedIrqBlocker lock;
    end = pulses.end();
    stamp = System::GetTick();
    lost = overflow.exchange(false);
  }
  uint32_t pulse;
  if (lost)
    engine.clock.reset();
  while (pulses.pop(end, pulse))
    if (!lost)
      engine.clock.byte(0xf8, timer.convert(pulse));
  engine.update(io, timer.convert(stamp));
  for (int i = 0; i < 4; ++i)
    std::fill(out[i], out[i] + n, 0.f);
}
} // namespace
int main() {
  hw.Init();
  hw.SetAudioBlockSize(48);
  hw.gate_output.Write(false);
  io.write(0, 0);
  io.write(1, 0);
  hw.StartAdc();
  System::Delay(10);
  for (auto &knob : hw.controls)
    knob.SetCoeff(1);
  MidiUartHandler::Config cfg;
  cfg.transport_config.rx_buffer_size = 8;
  hw.midi.Init(cfg);
  timer.frequency = System::GetTickFreq();
  timer.raw = System::GetTick();
  hw.midi.StartReceiveRt(realtime);
  hw.StartAudio(control);
  uint32_t last = System::GetNow();
  for (;;) {
    hw.midi.Listen();
    while (hw.midi.HasEvents())
      hw.midi.PopEvent();
    Column c;
    unsigned end = engine.columns.end();
    while (engine.columns.pop(end, c))
      scope.push(c);
    uint32_t now = System::GetNow();
    if (now - last >= 40) {
      last = now;
      io.present(scope.render());
    }
  }
}
