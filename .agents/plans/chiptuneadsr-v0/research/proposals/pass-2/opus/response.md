**Proposal: step-domain dual ADSR, portable core, thin Patch shell**

**Behavior**
- CV OUT 1/2 carry envelopes 1/2. They are the only DC-coupled multi-level outputs. Audio outs stay silent.
- Knobs A/D/S/R are shared by both voices. A/D/R run 0–10 s (exponential), S 0–100%. Segments are linear.
- Depth quantizes the envelope only: `round(level × (2ⁿ−1))`, in uint32/uint64 math.
- Ticks per step, by depth:

| Bits | 32–25 | 24–17 | 16–13 | 12–9 | 8–7 | 6–5 | 4–3 | 2 |
|---|---|---|---|---|---|---|---|---|
| Ticks | 1/16 | 1/4 | 1 | 2 | 6 | 8 | 12 | 24 |

- Stage time rounds to whole steps: zero is instant, nonzero is at least one step. Gate-on steps immediately and restarts that voice's phase. Retrigger and release start from the current level.
- Clock: 120 BPM internal at boot. After 500 ms without F8, free-run at the last tempo. FA resets phase. FC shows STOP but never freezes envelopes. Subticks wait at the next tick boundary if F8 is late.
- Unpatched gates idle at 0 V.

**Tradeoffs**
- The DAC is 12-bit, so depths above 12 differ mainly in timing.
- Low depths make short stages coarse, deliberately.
- 1 ms blocks add up to 1 ms of gate latency.

**Files and ownership**
- `src/core/{envelope,quantizer,clock,controls,gate,engine}`: all logic, no libDaisy
- `src/ui/`: 128×64 framebuffer, font, scopes
- `src/hw/`, `src/main.cpp`: the callback owns the engine and DAC. The MIDI ISR sends timestamped events through a ring. The main loop owns the OLED and reads snapshots.
- `tests/`, `bench/`, `tools/`, `third_party/{libDaisy,DaisySP}` (pinned submodules)
- `Makefile`, `QUESTIONS.md`, `docs/{toolchain,device-checklist}.md`

The implementer owns everything except flashing and device results, which are Matt's.

**Ordered work**
1. Pin submodules. Install the aarch64-host Arm toolchain in `~/opt`; record version and checksum. Link an empty firmware.
2. Write `QUESTIONS.md` (blocked) with defaults: CV outs, 0–10 s, free-run, envelope only.
3. Build core and tests.
4. Build UI, renders and snapshots.
5. Add hardware shell, size report and checklist.
6. Run two review passes with Opus, Sol and agy. Astra doesn't fill Sol's seat.

**Acceptance**
- Tests cover every depth's level count and tick value, retrigger during release, gate shorter than attack, sustain 0 and 1, and clock start, stop, loss and ±2 ms jitter.
- Raw F8/FA/FC bytes, including inside other messages, pass through the parser.
- At 120 BPM, a step is 500 ms at 2 bits and 1.302 ms at 32.
- PNGs show envelopes, both scopes, depth, BPM and tick rate.
- Firmware links, with flash and RAM reported. The callback has no allocation or printf.

**Verification**
```
make test
make sanitize
make bench
make render
make firmware
make size
```
Matt only: `make program-dfu`

**Release blockers (Matt):** measured 0 V and full-scale on both CV outs, gates, Type A MIDI sync, encoder direction, OLED, and callback load. Device behavior stays unverified until he reports.

**Gaps**
- No `mpcboy` checkout was at `~/git/mpcboy`, so its conventions are unconfirmed.
- The default Python lacks matplotlib; `tools/` should write PNGs using the standard library.
