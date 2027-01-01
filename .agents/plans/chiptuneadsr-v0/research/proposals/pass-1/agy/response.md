# `chiptuneadsr` v0 — Design Proposal

## 1. Design Decisions

### Hardware Mapping & Outputs (Original Electrosmith Daisy Patch)
- **CV Out 1 / 2 (`DAC_CHN1`, `DAC_CHN2`, 12-bit, 0–5 V):** Voice 1 and Voice 2 quantized unipolar envelopes (`0..4095`).
- **Gate In 1 / 2 (`GATE_IN_1`, `GATE_IN_2`):** Independent triggers/gates for Voice 1 and Voice 2.
- **Gate Out (`gate_output`):** Composite active-envelope OR gate (`HIGH` while either voice is non-idle).
- **Audio Outs 1–4:** Muted (`0.0f`). Patch audio outputs are AC-coupled and unsuitable for DC envelopes.
- **Controls (`CTRL_1..4`):** Shared globally across both voices: `CTRL_1` Attack, `CTRL_2` Decay, `CTRL_3` Sustain, `CTRL_4` Release (Patch hardware sums each knob with its normalized 0–5 V CV jack; firmware clamps to `[0.0, 1.0]` with 1-pole smoothing).
- **Encoder:** Rotation selects integer bit depth `b ∈ [2, 32]` (clamped, no wrap; default `4` bits = 16 levels). Press toggles editing internal fallback BPM (`30..300`, default `120`) when no external MIDI clock is locked, auto-returning to bit depth after 3 s idle or second click.

### Bit Depth, Stepping & MIDI Clock Timing
- **MIDI Clock (`0xF8`, 24 PPQN):** Estimates tick rate `tick_hz = 24 * BPM / 60` from `0xF8` timestamps (EMA-smoothed; fast resync on >15% tempo jump; lock requires 2 consecutive valid intervals in `[20, 300]` BPM). `0xFA` (Start) resets tick phase without triggering voices; `0xFC` (Stop) does not freeze active envelopes.
- **Amplitude Quantization:** For bit depth `b ∈ [2, 32]`, there are $2^b$ discrete levels ($M = 2^b - 1$ step intervals). Normalized level $u \in [0, 1]$ quantizes via `round(u * M) / M` (using `uint32_t`/`double` cleanly up to $2^{32}-1$), then maps to 12-bit DAC `round(q * 4095)`.
- **Tick-Synced Stepping:** Each stage duration $D_{\text{ticks}}$ is expressed in MIDI ticks (24 PPQN). Phase advances at a constant linear slope in MIDI-tick time (`dt_ticks = dt_sec * tick_hz` at the 1 kHz control tick), yielding uniform quantized stair-steps of exact width:
  $$\text{ticks\_per\_step}_{\text{stage}} = \frac{D_{\text{ticks}}}{2^b - 1}$$
  - At low bit depths (e.g., 2–4 bits), each level holds for multiple/fractional MIDI ticks (e.g., 1-beat decay = 24 ticks → 8 ticks/step at 2-bit, 1.6 ticks/step at 4-bit), locked to tempo.
  - At high bit depths (12–32 bits), sub-tick interpolation prevents 48 Hz MIDI-tick zippering while preserving tempo-locked stage lengths.
- **ADSR Semantics (Doepfer A-140):** `IDLE → ATTACK → DECAY → SUSTAIN → RELEASE → IDLE`. Retriggering during Decay/Release starts Attack from the current level (no click-to-zero reset). Dropping Gate during Attack enters Release from the partial level reached. Sustain edits track live during `SUSTAIN`.

### Parameter Ranges
- **A, D, R (`CTRL_1, 2, 4`):** Deadzone `< 0.01` → `0` ticks (instant jump). Otherwise exponential taper `0.5 * 384^((x - 0.01) / 0.99)` covering **0.5 to 192 MIDI ticks** (1/48 beat to 8 beats; `10.4 ms–4.0 s` at 120 BPM, midpoint `~9.8` ticks).
- **Sustain (`CTRL_3`):** Linear `[0.0, 1.0]` with `< 0.01 → 0.0` and `> 0.99 → 1.0` deadzones, quantized to active bit depth `b`.

### Unplugged Behavior
- **MIDI In unplugged / clock silent:** After **500 ms** without `0xF8`, switches cleanly from `EXT` to `INT` free-running 24 PPQN clock at `120 BPM` (or user-adjusted fallback BPM). Envelopes remain fully playable.
- **Gate 1 / 2 unplugged:** Hardware pulls low (`State() == false`); idle voice outputs `0 V` (`DAC = 0`) and draws a flat baseline on its scope.
- **CV In 1–4 unplugged:** Patch hardware normalizes directly to front-panel knobs; plugged CV sums and clamps to `[0.0, 1.0]`.

### OLED Display (`128×64`, ~30 Hz)
- **Top bar (`y = 0..11`):** Bit depth (`4b`..`32b`), clock source (`EXT`/`INT`), BPM, and MIDI tick rate (`Hz`), e.g. `4b  EXT 120 48Hz`.
- **Dual scopes (`y = 14..37` Voice 1, `y = 40..63` Voice 2):** Two independent 120-sample scrolling waveforms (~4 s window at 30 Hz) with voice labels (`1`/`2`) and gate-high indicators.

### Real-Time Split
- **1 kHz Audio Callback (48 kHz / 48-sample block):** Reads controls/gates, drains lock-free SPSC MIDI-event queue, steps `Engine`, writes `DAC_CHN1/2` and `gate_output`, mutes audio outs. Keeps gate/envelope jitter ≤ 1 ms regardless of OLED SPI transfer time.
- **Main Loop:** Calls `hw.midi.Listen()` continuously (timestamping real-time bytes with `System::GetUs()`) and renders `OledRenderer` to `hw.display.Update()` at 30 Hz from a copied snapshot.

---

## 2. Tradeoffs
- **Shared A/D/S/R vs. Per-Voice Paged Editing:** Shared knobs match Patch's 4-knob panel with zero hidden state or soft-takeover friction; per-voice editing is deferred.
- **Linear Quantized Slopes vs. Exponential (RC) Slopes:** Linear slopes yield uniform, audibly chiptune stair-steps (NES/Game Boy style) and exact `stage_ticks / (2^b - 1)` timing, pairing naturally with exponential Eurorack VCAs; A-140 RC curves are omitted in v0.
- **Sub-Tick Interpolated MIDI Clock vs. Strict Integer-Tick Latching:** Sub-tick interpolation preserves smooth 12–32 bit envelopes instead of capping update rate at 48 Hz (120 BPM), while still holding exact multi-tick steps at 2–4 bits.
- **32-Bit Math into 12-Bit Hardware DAC:** Patch's STM32 DAC is physically 12-bit (`0..4095`); depths `13..32` retain full internal resolution and smooth stepping, rounding at the DAC boundary.
- **Zero-Dependency Native C++ Test Harness vs. External Framework:** Avoids network/submodule dependencies on host `aarch64` while keeping full `ctest` integration.

---

## 3. Ownership & File Plan

| Area / Owner | Files | Responsibility |
|---|---|---|
| **Core DSP & Timing** (`chiptuneadsr_core`, portable C++17, no libDaisy) | `src/core/types.h`<br>`src/core/quantizer.{h,cpp}`<br>`src/core/midi_clock.{h,cpp}`<br>`src/core/adsr_voice.{h,cpp}`<br>`src/core/engine.{h,cpp}` | Constants/structs, `2..32`-bit quantization & 12-bit DAC mapping, 24 PPQN parser/estimator/fallback clock, A-140 voice state machine & tick-synced stepping, dual-voice coordinator & scope ring buffers. |
| **Core UI Renderer** (`chiptuneadsr_core`, portable C++17) | `src/core/oled_renderer.{h,cpp}` | Pure `128×64` 1-bit framebuffer drawing (status bar + dual scrolling scopes + bitmap 5×7/6×8 glyph set). |
| **Firmware HAL** (ARM / libDaisy only) | `src/firmware/main.cpp`<br>`Makefile` | `DaisyPatch` init, 1 kHz audio callback, lock-free MIDI queue, DAC/Gate I/O, 30 Hz OLED blit, libDaisy ARM build (`make`; flashing manual by Matt only). |
| **Native Build & Tests** (Host `aarch64` `g++`/`cmake`) | `CMakeLists.txt`<br>`tests/test_main.cpp`<br>`tests/test_quantizer.cpp`<br>`tests/test_midi_clock.cpp`<br>`tests/test_adsr_voice.cpp`<br>`tests/test_engine_and_ui.cpp` | Native static library build and unit tests covering all quantization, MIDI clock, ADSR state/timing, dual-voice isolation, and OLED rendering logic. |
| **Docs** | `README.md` | Panel map, stepping formula, unplugged behavior, native test commands, and Matt's manual ARM build/DFU flash steps. |

---

## 4. Ordered Implementation Plan
1. **Build scaffold (`CMakeLists.txt`, `src/core/types.h`, `tests/test_main.cpp`):** Establish portable C++17 `chiptuneadsr_core` target and zero-dependency `ctest` runner.
2. **Quantizer (`src/core/quantizer.{h,cpp}`, `tests/test_quantizer.cpp`):** Implement `[2, 32]` clamping, `uint32_t`/double level quantization, 12-bit DAC scaling, and boundary/monotonicity tests.
3. **MIDI Clock (`src/core/midi_clock.{h,cpp}`, `tests/test_midi_clock.cpp`):** Implement `0xF8`/`0xFA`/`0xFC` handling, 2-pulse lock, BPM/tick-Hz estimation, 500 ms dropout fallback to `INT` 120 BPM (adjustable `30..300`), and timing tests.
4. **ADSR Voice (`src/core/adsr_voice.{h,cpp}`, `tests/test_adsr_voice.cpp`):** Implement A-140 state machine, knob taper, tick-synced stepping (`stage_ticks / (2^b - 1)`), retrigger/short-gate/live-sustain rules, and timing/level tests across bit depths and tempos.
5. **Dual Engine & OLED Renderer (`src/core/engine.{h,cpp}`, `src/core/oled_renderer.{h,cpp}`, `tests/test_engine_and_ui.cpp`):** Integrate both voices, shared smoothed/clamped controls, encoder depth/fallback-BPM mode, composite Gate Out, scope ring buffers, `128×64` framebuffer renderer, and integration/UI tests.
6. **Daisy Patch HAL & Build Docs (`src/firmware/main.cpp`, `Makefile`, `README.md`):** Wire `DaisyPatch` I/O with 1 kHz callback + SPSC MIDI queue + 30 Hz OLED blit; document ARM build and Matt-only DFU flashing.

---

## 5. Acceptance Criteria
- Gate 1 and Gate 2 trigger and release Voice 1 and Voice 2 completely independently; unplugged gate holds `0 V`.
- Encoder selects every integer bit depth from `32` down to `2` with hard clamping; DAC outputs match exact quantized levels (`0..4095`).
- MIDI `0xF8` at 24 PPQN sets BPM and tick rate accurately across `30..300` BPM; unplugged/silent MIDI falls back to `INT 120 BPM` within 500 ms and re-locks cleanly on reconnect without freezing envelopes.
- Step widths match `stage_ticks / (2^b - 1)` within ≤ 1 control tick across tested bit depths (`2, 4, 8, 12, 32`) and tempos (`60, 120, 240` BPM).
- A-140 edge cases pass: zero-time stages, gate drop mid-Attack, retrigger mid-Release without zero reset, live Sustain modulation.
- OLED renderer draws bit depth, `EXT`/`INT` + BPM + tick Hz, and two distinct scrolling voice scopes cleanly within `128×64` bounds.
- All native C++ tests build cleanly with `-Wall -Wextra -Werror` and pass via `ctest`. Firmware HAL compiles cleanly once Matt supplies `arm-none-eabi-g++` + `libDaisy`; flashing is performed exclusively by Matt.

---

## 6. Verification Commands

**Native build and unit tests (run on this host):**
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
ctest --test-dir build --output-on-failure -V
```

**Sanitizer pass (optional confidence check on host):**
```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build-asan -j
ctest --test-dir build-asan --output-on-failure
```

**ARM firmware build & flash (Matt only, once `arm-none-eabi-g++` and `libDaisy` are installed):**
```bash
make LIBDAISY_DIR=/path/to/libDaisy
# Manual DFU flash by Matt only:
# make LIBDAISY_DIR=/path/to/libDaisy program-dfu
```
