# chiptuneadsr v0 — Revised Design Proposal

## Design, Defaults & Tradeoffs
- **Pure-C++ Core (`src/core/`, zero libDaisy):** Custom dual ADSR state machine, 32→2-bit quantizer (`uint64_t` `2^b-1` levels; bypassed at 32-bit to avoid float24 loss), raw-byte MIDI realtime parser (`0xF8`/`0xFA`/`0xFC`), knob/encoder mapper, gate edge detector, and 128×64 OLED renderer behind thin `IHw`/`IDisplay` interfaces. *Tradeoff:* Writing custom ADSR/MIDI/OLED layers instead of coupling to DaisySP `Adsr` and libDaisy adds ~300 LOC, but enables deterministic host testing, exact byte injection, and fake-framebuffer PNG snapshots.
- **I/O & Product Defaults:** Envelopes 1/2 drive DC-coupled 12-bit DAC CV OUT 1/2 (0–5 V nominal; Rev 8 schematic's 0–10 V CV1 label requires Matt's voltmeter check). Audio OUT 1/2 run AC-coupled VCA passthrough (`in[0]*env1`, `in[1]*env2`); Gate OUT mirrors `env1 || env2`. Shared `CTRL_1..4` (clamped 0–1) set A/D/S/R (exp 2 ms–4 s, linear sustain 0–1). Encoder selects 32→2 bits, driving both amplitude quantization and MIDI-clocked step cadence (`ticks_per_step` from 24 PPQN + bit depth, interpolated at high depths). Missing MIDI clock falls back to internal 120 BPM after 500 ms. *Tradeoff:* >12-bit depths exceed DAC resolution electrically, remaining visible in VCA/OLED.
- **Real-Time Firmware (`src/fw/`):** 48 kHz / 48-sample blocks; `StartReceiveRt()` timestamps `0xF8`/`0xFA`/`0xFC` into lock-free atomics; zero heap allocation or `printf` in the audio callback; main loop updates OLED ≤30 Hz (`Font_6x8`, two stacked scopes, bit depth, BPM/tick rate); targets `BOOT_NONE` (<128 KB flash).

## Ownership & Files
- **Implementer:**
  - `QUESTIONS.md` (`status: blocked`): 4 Matt questions with defaults (CV vs audio outs, curve ranges, no-MIDI-clock behavior, envelope/audio/both quantization).
  - `third_party/libDaisy` (`d74d16d`), `third_party/DaisySP` (`2c72eaf`) pinned submodules.
  - `scripts/install-arm-toolchain.sh`, `TOOLCHAIN.txt`: user-local `~/opt` aarch64-host Arm GNU/xPack install (no sudo).
  - `src/core/{adsr,quantizer,midi_clock,controls,oled_ui,framebuffer,hal}.{hpp,cpp}`
  - `src/fw/{main,patch_hal}.cpp`, `Makefile` (single targets for firmware, tests, sanitizers, bench, artifacts).
  - `tests/{unit,bench,render_artifacts}.cpp`, `scripts/plot_artifacts.py` (CSV/WAV, envelope PNGs, 128×64 OLED PNG).
  - `docs/ON-DEVICE-CHECKLIST.md` (release-blocker device checks, `mpcboy`-style).
- **Reviewers (Opus, Sol, agy; never Astra for Sol):** Two full review passes.
- **Matt:** Resolves `QUESTIONS.md`, flashes hardware, completes on-device checklist.

## Ordered Work
1. Write `QUESTIONS.md`, pin submodules, install `~/opt` Arm toolchain, scaffold `Makefile`.
2. Build `src/core/` and fake 128×64 framebuffer.
3. Add host unit tests (retrigger in release, gate < attack, sustain 0 & 1, 2-bit & 32-bit, raw `0xF8`/`0xFA`/`0xFC` start/stop/jitter), ASan/UBSan build, benchmark, and CSV/WAV/PNG + OLED PNG generators.
4. Implement `src/fw/`, compile/link firmware, record flash/RAM, verify callback has no allocation/`printf`.
5. Run 2-pass Opus/Sol/agy review; publish PR artifacts, memory report, and `docs/ON-DEVICE-CHECKLIST.md`.

## Acceptance & Verification Commands
- Host, sanitizers, bench, artifacts: `make test && make test-san && make bench && make artifacts`
- Firmware build & size: `make firmware && arm-none-eabi-size build/chiptuneadsr.elf`
- Callback audit: `arm-none-eabi-nm build/chiptuneadsr.elf` (verify no `malloc`/`printf` in audio callback).
- Flash (Matt only; device unverified until checklist passes): `make program-dfu` (DFU mode; known `dfu-util` Error 74 is benign).
