### Explicit Requirements Check

All explicit requirements from Matt's brief are addressed by the plan: original `DaisyPatch` target, independent Gate 1/2 voices to DC-coupled CV OUT 1/2, encoder bit depth 32 down to 2 (boot 32), MIDI clock + bit depth determining ticks per step, CTRL 1–4 as A/D/S/R, OLED showing two scopes + depth + BPM/tick rate, unplugged free-run (`INT`), host native test plan, and Matt-only flashing.

---

### Concrete Engineering Blockers & Corrections

1. **`System::GetUs()` does not wrap at `2^32` (breaks every ~21.47 s) + 32-bit unplugged aliasing**
   - **Blocker:** In libDaisy on STM32H7, `System::GetUs()` divides the 32-bit `TIM2` hardware tick counter (200 MHz default, 240 MHz boost) down to microseconds, so it rolls over from `~21,474,836` to `0` every ~21.47 s—not at `2^32`. Unsigned 32-bit subtraction on `System::GetUs()` yields a bogus ~4,273 s delta every 21.47 s, causing periodic clock timeouts and envelope jumps. Separately, keeping a raw 32-bit `last_pulse_ts` seed across unplugged idle spans aliases after `2^32` µs (~71.58 min).
   - **Correction:** Timestamp F8 events and 1 kHz callbacks with `System::GetTick()` (true 32-bit rollover) and `System::GetTickFreq()`. In `AudioCallback`, convert `uint32_t` tick deltas to monotonic `uint64_t` microseconds (carrying sub-µs remainder) before feeding `src/core/`, and expire the acquisition seed / saturate the 500 ms timeout counter once timed out.

2. **Strict inclusive 30–300 BPM check rejects real 30 BPM and 300 BPM clocks**
   - **Blocker:** At 24 PPQN, exact pulse intervals are `8,333.333... µs` (300 BPM) and `83,333.333... µs` (30 BPM). With integer microsecond timestamps, 300 BPM alternates `8333, 8333, 8334 µs` and 30 BPM alternates `83333, 83333, 83334 µs`. Under strict `30.0 <= bpm <= 300.0`, `8333 µs` (`300.012 BPM`) and `83334 µs` (`29.99976 BPM`) are rejected, repeatedly discarding the acquisition window and preventing lock at both endpoints (including the `300BPM 120Hz` screen-contract case). At 31,250 baud, one interleaved MIDI byte also adds up to 320 µs of UART jitter.
   - **Correction:** Specify the accepted interval window explicitly in integer microseconds (at minimum `8333–83334 µs`, or a small jitter margin with estimated/displayed BPM clamped to `30–300`), and test 30 BPM and 300 BPM alternating integer-µs streams in native tests.

3. **MIDI receive path omits `StartReceiveRt`, `Listen()` recovery, non-RT queue draining, and ISR timestamp ordering**
   - **Blocker:**
     - Using plain `StartReceive()` queues events for main-loop draining and gets batched behind blocking OLED SPI updates; libDaisy 9.0.0 (`d74d16d`) requires `hw.midi.StartReceiveRt(callback)` to timestamp `0xF8` synchronously in the UART/DMA ISR.
     - Without calling `hw.midi.Listen()` in the main loop, framing/overrun errors during TRS MIDI unplug/replug permanently halt UART reception; without draining `hw.midi.PopEvent()`, interleaved Notes/CCs fill the 256-event queue.
     - If the UART ISR preempts `AudioCallback` after `AudioCallback` reads `now`, a popped F8 event can have `event_ts > now`; unsigned `(now - event_ts)` underflows to ~4,295 s, causing an immediate false timeout and snapping envelopes to completion. Also, handling SPSC overflow from the UART ISR directly would violate callback sole-ownership.
   - **Correction:** Use `hw.midi.StartReceiveRt(cb)` to push raw `GetTick()` F8 timestamps into an acquire/release atomic SPSC queue carrying an atomic overflow flag/counter consumed by `AudioCallback` (which drops acquisition state on overflow). In `AudioCallback`, read `now_tick` *after* draining queued F8 events (or defer any event with `(int32_t)(event_tick - now_tick) > 0` to the next block). In `main()`, call `hw.midi.Listen()` and drain `hw.midi.PopEvent()` regularly, and verify in `libDaisy/src/hid/midi.h` at `d74d16d` that `Listen()` error-restart preserves the RT callback.

4. **Floating-point tick accumulation breaks exact 2-bit threshold ties and stage-boundary timing**
   - **Blocker:** Accumulating `elapsed_ticks += dt_us * (ticks_per_sec / 1e6)` in `double` drifts on binary fractions: at exact 120 BPM (48 ticks/s), 500 steps of `500 µs` (`250 ms` = 12 ticks) yields `11.999999999999861` -> logical code `1` instead of `2` (failing the tick-12 tie assertion), and 500 steps of `1000 µs` (`500 ms` = 24 ticks) yields `23.999999999999723 < 24.0` (delaying Attack->Decay by one update). Also note that a 3-interval median of alternating `20833, 20833, 20834 µs` pulses is always `20833 µs` (`48.000768 ticks/s`, +16 ppm), not `20833⅓ µs`.
   - **Correction:** Accumulate integer microseconds `seg_us` within each constant-tempo span and compute `elapsed_ticks = seg_base_ticks + (double(seg_us) * ticks_per_sec) / 1e6` (folding into `seg_base_ticks` only when tempo changes), making exact rational boundaries independent of update step size. Test the 2-bit exact tie vector at internal 120 BPM (and account for the 16 ppm `20833 µs` median bias when testing pulsed 120 BPM).

5. **Unclamped `AnalogControl` outputs and boot settling break first-sample knob latching**
   - **Blocker:** `libDaisy`'s `AnalogControl::Process()` does not clamp its output to `[0, 1]`, and summed ±5 V Eurorack CV plus hardware offsets can push values `< 0` or `> 1`; the plan only clips the top bin endpoint, leaving `< 0` bin underflow and out-of-range sustain unhandled. Additionally, `DaisyPatch::Init()` sets a 2 ms slew filter starting at `0.0`: starting audio immediately after `StartAdc()` means a gate high on sample 0 ("Treat high on the first sample as a rising edge") latches `0.0` instead of the physical knob settings.
   - **Correction:** Clamp all four normalized control values to `[0.0, 1.0]` before both 14-bin mapping and linear sustain. Keep smoothing single-layered, and prime ADC DMA + `ProcessAnalogControls()` (or seed from settled ADC readings over ~10–20 ms) before calling `StartAudio()`.

6. **C++14 / `-fno-exceptions -fno-rtti` build mismatch and unspecified `APP_TYPE` / bootloader impact**
   - **Blocker:** `libDaisy/core/Makefile` defaults to `-std=gnu++14 -fno-exceptions -fno-rtti`, whereas modern host `g++` defaults to C++17+ (e.g., `std::clamp` compiles on host and fails ARM cross-build). `core/Makefile` also flattens `CPP_SOURCES` via `notdir` into `build/*.o` and requires an explicit include path for `../src/core/`. Finally, Step 4 requires checking the map against "the pinned linker script" without declaring `APP_TYPE`: default `BOOT_NONE` has a strict 128 KB internal flash limit (`STM32H750IB_flash.lds`) and overwrites an installed Daisy bootloader when flashed.
   - **Correction:** Compile `src/core/` with `-std=gnu++14 -fno-exceptions -fno-rtti` in the native root `Makefile` too (or explicitly set `CPP_STANDARD` in both), keep source basenames unique, and add `C_INCLUDES += -I..` in `firmware/Makefile`. Explicitly declare `APP_TYPE = BOOT_NONE` (128 KB flash budget, `STM32H750IB_flash.lds`, no `-u _printf_float`)—or `BOOT_SRAM` if Matt uses the Daisy bootloader—and warn Matt that flashing `BOOT_NONE` overwrites the Daisy bootloader.

---

### Minor Spec Ambiguities to Tighten Before Implementation

- **Per-callback causal ordering:** Pin the exact order per 1 kHz step: drain F8 events in timestamp order (advancing voices prospectively to each F8 timestamp, updating tempo) -> advance voices to `now` -> apply encoder depth -> quantize old stage at `now` to get the current logical level -> process gate edges starting from that level at `now` -> emit DAC codes -> update 10 ms scope min/max column.
- **Hardware API details:** Specify `hw.gate_input[i].State()` (not `Trig()`, which only returns rising edges and mutates internal state), clearing all **4** audio output channels (`out[0..3]`), and acquire/release atomics (`std::atomic` / `__DMB()`) for both SPSC queues on Cortex-M7.
- **OLED & bench notes:** Clarify "Gates and scopes share a horizontal time axis" to "Both voice scopes share a horizontal time axis" (no gate-trace rows exist in `y=12–36` / `y=39–63`, and note 1-char labels in `Font_6x8` or 2-char in `Font_4x8` for the 8 px label column). In Step 5, note the Rev 8 schematic's `0–10 V` vs `0–5 V` label discrepancy on CV OUT 1 so Matt checks full-scale voltage on both jacks first.
