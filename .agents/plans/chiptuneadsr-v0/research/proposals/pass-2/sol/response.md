Propose a CV-first dual ADSR with a portable C++ core and a thin Daisy Patch adapter.

- **Behavior:** Gate 1/2 independently drive CV OUT 1/2. Shared A/D/S/R controls affect both voices; clamp the hardware-summed knob/CV readings. Use linear segments, release immediately from the current level on gate fall, and retrigger attack from the current level. Leave audio outputs silent and gate output low. Dedicated CV outputs hold sustain; their 12-bit DACs limit observable resolution above 12 bits.

- **Stepping:** Encoder detents select 32→2 bits, clamped without wrapping. Quantize envelopes only: `round(x·L)/L`, with `L=2^b−1`, using double precision and 64-bit arithmetic. Map A/D/R logarithmically to 1/64–16 quarter notes; sustain maps linearly to 0–1. At 24 PPQN, a full-scale segment spanning `d` quarters has `24d/L` ticks per level. Interpolate fractional ticks using a sample-rate phase accumulator; evaluate directly without iterating through levels. High depths become sample-rate limited.

- **Clock and display:** Timestamp raw MIDI realtime bytes near receipt; parse `0xF8`, `0xFA`, and `0xFC` in the portable core. Smooth clock jitter; Start resets clock phase without triggering envelopes. Stop or missing clock falls back to the last tempo, initially 120 BPM. Unplugged gates remain idle. Render two stacked scopes, depth, BPM and tick rate at 25 Hz through the same 128×64 framebuffer used by host snapshots. Use bounded event queues and snapshot handoff; callback code owns envelope state.

- **Files and ownership:** Implementer owns `src/core/`, `src/ui/`, `src/platform/`, `tests/`, `tools/`, `Makefile`, `.gitmodules`, `docs/BUILD.md`, `docs/DEVICE-CHECKLIST.md`, and `QUESTIONS.md`. Pin libDaisy/DaisySP to the reference’s full commit IDs. Record toolchain version, URL and checksum; install an official aarch64-host Arm GNU release under `~/opt` without sudo. Matt owns flashing and physical acceptance. Future review requires two passes with Opus, Sol and agy.

- **Ordered work:** (1) Record four blocked question entries—routing, curve ranges, clock absence, quantization scope—with the defaults above; inspect mpcboy’s verification conventions. (2) Establish reproducible builds. (3) Implement/test core. (4) Add adapter and framebuffer. (5) Produce artifacts, size reports, benchmark and reviews.

- **Acceptance and commands:** Proposed targets: `make host-test`, `make sanitize`, `make benchmark`, `make artifacts`, and `make firmware`. Cover retrigger during release, short gates, sustain endpoints, exact 2/32-bit behavior, raw MIDI start/stop/jitter and timing/level boundaries. Artifacts include CSV envelopes, PNG plots, OLED snapshots, ELF/BIN/map and flash/RAM reports. Matt alone runs `make program-dfu`; measured CV spans, timing, routing, clock recovery and callback load remain release blockers and unverified until he reports results.

This response proposes work only; nothing is edited or pushed.
