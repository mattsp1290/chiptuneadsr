**Proposed v0:** two independent, linear, stepped ADSRs sharing A/D/S/R controls and bit depth, implemented as a portable C++ core with a thin libDaisy adapter.

- **Outputs and controls:** Gate 1 → CV OUT 1; Gate 2 → CV OUT 2, each nominally 0–5 V. Audio outputs remain zero; gate output stays low. Top controls map left-to-right to A/D/S/R. Encoder selects every integer depth from 32 down to 2; default 12. Encoder press has no function.
- **Envelope behavior:** Each voice owns its stage, level and timing. Rising gate starts attack from its current level; falling gate starts release from its current level. Attack reaches full scale, decay reaches sustain, and sustain lasts while gate remains high. Shared settings are captured on each stage entry, so turning a knob does not restart an active segment.
- **Ranges and stepping:** A/D/R select 1–192 MIDI-clock ticks using a logarithmic knob mapping; sustain is linear 0–100%. Define **ticks per step = 33 − depth**, giving 1–31 ticks. Each timed stage takes `ceil(selected_ticks / ticks_per_step)` steps, with linear increments and exact endpoints. Gates reset that voice’s step phase. Lower depths therefore produce both coarser amplitudes and longer holds.
- **Amplitude:** Quantize normalized levels to `2^depth − 1` intervals using safe 64-bit arithmetic, then round to the physical DAC range. The original Patch has 12-bit CV DACs: settings above 12 affect timing but cannot produce additional physical voltage resolution. [libDaisy hardware implementation](https://raw.githubusercontent.com/electro-smith/libDaisy/master/src/daisy_patch.cpp)
- **Clock and unplugging:** Derive tempo from MIDI Timing Clock’s 24 pulses per quarter note. Timestamp reception, filter pulse intervals and interpolate ticks locally. Boot at internal 120 BPM; after losing MIDI, retain the last valid tempo and show `HOLD`. Declare loss after `max(500 ms, four estimated pulse intervals)`; reacquire after three consistent intervals without resetting envelopes. Start/Continue/Stop do not control gate-driven envelopes. Unplugged gates read low and release normally. [MIDI message definitions](https://midi.org/summary-of-midi-1-0-messages)
- **Display:** Two rolling traces of emitted DAC levels, plus depth, BPM, ticks/step and `INT`/`MIDI`/`HOLD`. Refresh at 25 Hz from snapshots.

**Tradeoffs:** Shared controls keep operation immediate but prevent separate voice shapes. Linear segments make stepping predictable; this deliberately differs from analog exponential envelopes. Coarse stepping rounds stage durations upward by less than one step. DAC resolution limits high-depth amplitude differences. [ADSR reference](https://doepfer.de/a140.htm)

**Ownership, files and ordered work:** One firmware engineer owns implementation and native verification; Matt alone owns flashing and physical validation.

1. Define contracts and examples in `docs/design.md`.
2. Implement `src/core/{clock,envelope,quantizer,engine}.{hpp,cpp}` with native `tests/` and root `CMakeLists.txt`.
3. Add `src/firmware/main.cpp`, `src/firmware/Makefile` and a pinned libDaisy dependency; keep processing allocation-free and OLED work outside interrupts.
4. Document build, wiring and Matt’s measurement procedure in `README.md`.

**Acceptance and verification:** Native tests cover all depths, timing boundaries, independent gates, early release, retriggering, sustain endpoints, parameter capture, tempo changes, clock loss/recovery, timestamp rollover and DAC bounds. Expected transitions and step counts must match exactly; simulated long-run timing error must remain below one scheduler tick.

Planned commands:

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --parallel
ctest --test-dir build/native --output-on-failure
make -C src/firmware
```

The firmware build requires provisioning the currently missing ARM toolchain and libDaisy. Matt’s physical acceptance covers output polarity/range, independent triggering, measured step cadence and OLED responsiveness. No changes or device access performed.
