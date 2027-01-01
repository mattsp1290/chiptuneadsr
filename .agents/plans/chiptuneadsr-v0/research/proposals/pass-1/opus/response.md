# Proposal: tick-scaled integer envelope core with a thin Patch shell

**In short:** the knobs set stage lengths in MIDI ticks, and bit depth sets how many levels each stage is cut into. Ticks per step follows from those two: `stage ticks / (2^bits − 1)`. All timing and level logic is portable integer C++14, tested on the host. Only `main.cpp` touches libDaisy.

I did not read the other proposals or `decision.md`. `../daisy-patch-notes/` does not exist, so hardware facts come from libDaisy source, the Patch data brief and DaisyExamples.

## Behavior decisions

| Topic | Decision |
|---|---|
| Outputs | Voice 1 goes to CV OUT 1 and voice 2 to CV OUT 2, at nominal 0–5 V. Audio outs are silent and Gate Out is low. |
| Controls | CTRL 1–4 are A, D, S and R, **shared by both voices**. Gates, stages and levels are independent. |
| A/D/R range | 18 detented values with hysteresis: 0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 72, 96, 144, 192, 288, 384 ticks (384 is 4 bars of 4/4). Each is latched at stage entry. |
| Sustain | 0–100%, live. |
| Curve | Linear, with constant time per stage. Gate-off releases from the current level. A retrigger attacks from the current level without resetting to zero. |
| Encoder | One bit per detent, clamped to 2–32, starting at 32. Clockwise raises depth. The press is unused and nothing is saved. |
| Gates | They act immediately and are not quantized to the clock. |
| MIDI | Only timing clock (`0xF8`) matters, at 24 PPQN. Start, Stop and Continue do not reset envelopes. |
| No MIDI at boot | Free-run at 120 BPM and show `INT`. |
| MIDI clock lost | After 500 ms without a tick, free-run at the last tempo. The first new tick switches back to `EXT`. |
| Nothing patched | An unpatched gate reads low, so its voice idles at 0 V. An unpatched CV jack leaves the knob in control, because knob and jack are summed. |

**Stepping example:** a 24-tick attack at 4 bits has 15 steps of 1.6 ticks each. At 2 bits it has 3 steps of 8 ticks.

**Depth limit:** the DAC is 12-bit, so settings from 13 to 32 are effectively the same at the jack. The math is still exact at 32 bits, and the README should state the limit.

## Core design

- **Clock:** a monotonic Q16 tick position.
  - Each MIDI tick advances it to the next whole tick.
  - Between ticks it interpolates using the averaged period, and never passes the next tick early.
  - A late tick makes it hold; an early tick makes it jump forward. Stage lengths therefore cannot drift.
  - Periods outside 20–300 BPM still count as ticks but do not affect the tempo estimate.
- **Envelope:** `level = start + (target − start) × elapsed / length`, using a `uint32_t` level and 64-bit intermediates. Zero-length stages complete in the same update.
- **Quantizer:** rounds the level to `2^bits − 1` steps, then scales to 0–4095. Both endpoints are exact.
- **Scope:** one column per tick, holding the min and max for each voice. 128 columns cover about 5.3 beats, and short peaks stay visible.

**Runtime ownership**

| Context | Owns |
|---|---|
| MIDI receive callback | Pushes `System::GetUs()` timestamps into a single-producer, single-consumer ring |
| Audio callback (48 kHz, 12-sample blocks, 4 kHz updates) | Engine, gates, knobs, encoder and DAC writes |
| Main loop | `midi.Listen()`, draining the MIDI event queue, and drawing the OLED at about 30 Hz from a scope-column ring and atomic status values |

**OLED layout**
- Header: `BIT 4  120.0 EXT`
- Middle: two 23-pixel scopes
- Footer: attack ticks per step and tick rate, such as `1.60 T/S  48.0 Hz`

## Files

```
CMakeLists.txt             host tests only
Makefile                   firmware, wraps libDaisy core/Makefile
lib/libDaisy               submodule pinned to v9.0.0 (08087203)
src/core/clock.hpp         tick position, tempo, INT/EXT
src/core/envelope.hpp      one voice
src/core/quantizer.hpp     depth, DAC code, ticks per step
src/core/controls.hpp      tick table, hysteresis, depth clamp
src/core/scope.hpp         min/max columns and y mapping
src/core/spsc_ring.hpp     ISR-safe ring
src/core/engine.hpp        two voices plus shared settings
src/main.cpp               the only file that includes libDaisy
tests/test_*.cpp, tests/check.hpp
README.md                  controls, limits, build, Matt's flash steps
```

DaisySP is not needed.

## Ordered work

1. Add the host test harness, quantizer and controls with their tests.
2. Add the clock and its tests.
3. Add the envelope and engine with their tests.
4. Add the ring and scope with their tests.
5. Add the submodule, Makefile and `main.cpp`. This needs an ARM GCC toolchain, which is **not installed here**.
6. Write the README and bench checklist, then hand the `.bin` to Matt.

Steps 1–4 have no hardware dependency. One implementer should own the core headers, because they share types. Matt alone owns flashing and bench results.

## Acceptance

**Native tests**
- **Quantizer:** for every depth from 2 to 32, endpoints are exact and output is monotonic. Low depths produce exactly `2^bits` codes.
- **Clock:**
  - Exact tick counts at 20, 120 and 300 BPM, with jitter, early and late ticks, and bursts.
  - 500 ms loss and recovery.
  - Microsecond timer wraparound.
  - Position never moves backward.
- **Envelope:**
  - Every table length finishes on its exact tick.
  - Gate-off works in every stage, and a retrigger during release has no level jump.
  - All-zero times work, and sustain responds live.
  - A tempo change mid-stage keeps the tick length.
- **Engine:** gate 1 never changes voice 2, and the reverse. With no MIDI, a gate still completes an envelope at 120 BPM.
- **Controls and scope:** noise at a detent boundary does not flicker, depth clamps at both ends, and a one-update peak appears in its column.

**Firmware:** it links with no warnings from `src/`, and `src/core` contains no libDaisy include.

**Bench (Matt only):** jack-to-voice mapping, 0 V and full-scale voltage, encoder direction, unplugged behavior, clock loss and recovery, and OLED legibility.

## Verification commands

```sh
cmake -S . -B build-host -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror -fsanitize=address,undefined"
cmake --build build-host -j
ctest --test-dir build-host --output-on-failure -j
! grep -rnE 'daisy' src/core

git submodule update --init --recursive
make -C lib/libDaisy -j
make -j
arm-none-eabi-size build/chiptuneadsr.elf
```

Agents must never run `make program` or `make program-dfu`.

## Tradeoffs and risks

- **Interpolating between ticks, not stepping only on ticks:** tick-only stepping is simpler. But a 6-tick attack would have only 6 steps, so nearly every depth would sound the same. Interpolation keeps the encoder useful.
- **Constant time, not constant rate:** stages stay locked to the beat, but a retrigger from a high level rises more slowly than on a typical analog ADSR.
- **Shared A/D/S/R:** this matches the four-knob request and avoids pages and knob pickup. The cost is that the voices cannot have different shapes.
- **Latched times:** turning a knob during a 4-bar stage does nothing until the next stage.
- **Busy MIDI streams:** libDaisy delivers UART bytes in DMA batches, so dense non-clock traffic may bunch ticks. Counts stay exact, but motion between ticks may be uneven. If the bench shows this, use a smaller receive buffer.
- **Very short gates:** gates are polled every 0.25 ms, so shorter pulses can be missed.

**Confirmed in libDaisy v9.0.0:** `StartReceiveRt`, `Listen`, `GetUs`, `SetAudioBlockSize`, `Encoder::Increment` and `DacHandle::WriteValue`. Its MIDI parser also accepts clock bytes in the middle of other messages. Official Patch examples write envelopes and LFOs to DAC channels ONE and TWO. I have not compiled or run anything.
