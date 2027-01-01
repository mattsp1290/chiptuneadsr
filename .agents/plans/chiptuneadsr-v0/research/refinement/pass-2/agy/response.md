## Actionable findings

1. **Addendum gaps ([00-overview.md](../../../00-overview.md), [03-execution-handoff.md](../../../03-execution-handoff.md)):** [REQUIREMENTS-ADDENDUM.md](../../../REQUIREMENTS-ADDENDUM.md) requires `QUESTIONS.md` (`status: blocked`, defaults for CV/audio, ranges, no clock, quantization target) for non-defaultable items and "Astra doesn't fill Sol's seat." Add `QUESTIONS.md` or record its disposition under Matt's default instruction, and carry the Sol-seat rule into handoff.
2. **300 BPM jitter floor ([01-envelope-and-clock.md](../../../01-envelope-and-clock.md)):** At 300 BPM (8,333 µs nominal), per-timestamp ±1.3 ms jitter causes ±2.6 ms interval error (5,733 µs), failing the 6,500 µs floor. Clarify ±1.3 ms as interval jitter (matching 0–1.28 ms DMA batching) or lower the floor.
3. **Locked outlier state ([01-envelope-and-clock.md](../../../01-envelope-and-clock.md)):** Clarify whether an invalid interval while `EXT`-locked retains `EXT` (clearing the median window until 3 valid intervals or 500 ms timeout) or immediately switches to `INT`.
4. **Double ADC smoothing ([02-patch-and-display.md](../../../02-patch-and-display.md)):** `DaisyPatch` applies a 2 ms filter initialized at 0 on `controls[]`. Specify unsmoothed inverted reads (or `SetCoeff(1.0f)`) when priming and feeding the core's 10 ms smoother.

## Requirement coverage

Covered: dual Patch CV/gate ADSR, 2–32-bit clocked quantization, host C++ core/tests (`0xF8`/`0xFA`/`0xFC`), CSV/PNG and fake-OLED PNGs, local aarch64 ARM toolchain, pinned submodules, single make targets, sanitizer/bench/size gates, `program-dfu`, Matt-only board blockers. Partial: `QUESTIONS.md` and Sol-seat rule (finding 1).
