Read /home/punk1290/git/dotfiles/.agents/pstack/skills/poteto-mode/worker.md before anything else.
Focused final review. Return only remaining actionable findings in under 200 words. Include requirement coverage. No edits, contact, devices, tmux, agents or reading other reports. Review this exact revised plan including late build constraints; no firmware exists yet.
# Chiptune ADSR v0

Plan for Matt Spurlin's original Daisy Patch. No firmware has been implemented. Each gate controls its matching CV output. A note captures the four shared knob positions while both voices follow the same tempo and encoder depth. A full-range quarter-note attack at two bits crosses three voltage thresholds over one beat. Increasing depth adds thresholds without lengthening the attack.

## Application context

Inferred for a new personal firmware repository: has_active_users=false, backward_compatibility_required=false, feature_flags=not-applicable. No confirmation timestamp or digest exists. There are no prior firmware APIs, presets, migrations or rollout cohorts.

## Work order

1. [Envelope and clock](01-envelope-and-clock.md) defines the player controls, timing rules and deterministic native tests.
2. [Patch and display](02-patch-and-display.md) covers the DACs, MIDI receive path, interrupt ownership and both scope traces.
3. [Execution handoff](03-execution-handoff.md) specifies the host, cross-build and Matt-only bench checks.

[Selection record](research/decision.md) · [Grounding brief](research/brief.md) · [Technical references](research/sources.md)

The physical DAC and 1 ms update interval bound the staircase visible on the jacks. Adjacent high-depth settings can sound and look identical. The acceptance gates are the exact two-bit vector on host, independent gate operation, a reproducible ARM binary and Matt's scope measurements. This branch contains planning only.
# Envelope and clock contracts

Build the new portable C++14 core under src/core/ and native tests under tests/. Pass elapsed microseconds and gate levels into the engine. Give each voice its own stage, start level, target, duration and elapsed musical time. Share one settings snapshot and tempo estimator. Use double for normalized phase and amplitude and wide integer intermediates for code conversion. Never loop over virtual levels.

## Player controls

CTRL 1, 2 and 4 select attack, decay and release durations from the same ascending table of MIDI ticks: 1, 2, 3, 4, 6, 8, 12, 16, 24, 36, 48, 72, 96, 192. At 120 BPM that spans 20.83 ms to 4 s. Divide normalized control travel into 14 equal bins, clipping the top endpoint to bin 13. Apply control smoothing and 1% full-travel hysteresis around the current bin. CTRL 3 sets sustain linearly from 0 to 100%. Latch all four values on each voice's rising gate. A change between gate edges can therefore shape the second voice independently while the first finishes its note. Encoder turns apply globally at the next update, clockwise finer, one bit per detent, clamped to 2–32, boot 32. Press unused.

## Envelope and staircase

A rising gate attacks linearly from the quantized logical level of the old trajectory at the edge time to full scale. Decay then runs to the captured sustain level, held until the gate falls. Falling during any active stage releases from the quantized level at the edge time to zero. Rising during release starts a new attack. Treat high on the first sample as a rising edge. Idle stays at zero. Process an edge after advancing the old stage to the observation time. Carry excess elapsed time across timed stage boundaries.

For depth b let M = 2^b − 1 (compute in 64 bits). For normalized ideal ramp level x emit logical code floor(clamp(x,0,1) × M + 0.5); emit DAC code round(code × 4095 / M) using wide arithmetic. For a stage moving by amplitude d over T clock ticks, adjacent thresholds are T/(M × |d|) musical ticks apart. The first/last holds may be partial, and a flat stage has no thresholds. Use fractional musical ticks interpolated from tempo at every control update. High depths can cross many thresholds per update; emit the current code once. Changing depth requantizes the existing trajectory without restarting the timer. At 2 bits a 24-tick full attack emits DAC codes 0, 1365, 2730 and 4095, crossing at ticks 4, 12 and 20, then reaches its ideal endpoint at 24. At 32 bits the logical scale has 4,294,967,296 levels and the output still has 4096 possible codes.

## Tempo

Accept MIDI Timing Clock (F8, 24 pulses per quarter). Use onset timestamps at receive time. Boot at 120 BPM (48 ticks/s). First pulse seeds the timestamp. Lock on three consecutive intervals between 6,500 and 86,000 µs inclusive (receive-jitter allowance for nominal 30–300 BPM); clamp the estimate to that nominal range, using the median of the latest three accepted intervals. On an invalid interval discard the acquisition window and use that pulse as the next seed. Keep the current rate between pulses. At 500 ms without a valid interval, show INT and free-run at last valid tempo, or 120 before first lock. On timeout clear the seed and interval history. Reacquire by the same three-interval rule. Rejected traffic cannot postpone timeout. Apply rate changes prospectively, preserving elapsed musical phase. Gates start immediately, including between pulses. Ignore transport Start/Continue/Stop and all non-clock messages. Use unsigned wrap-safe elapsed times.

## Native acceptance

Propose a root make test target that builds a native executable with the host C++ compiler and no board headers. Drive synthetic time, including irregular update intervals. Check two overlapping gates, simultaneous edges, held and very short sampled gates, release during attack and decay, retrigger during release, knob latching, zero/full sustain and excess elapsed time. Sweep every bit depth, asserting bounded monotonic ramps, exact endpoints, 32-bit maximum without overflow and the 2-bit golden vector above including threshold ties. Test mid-stage depth changes and independent timers. Feed 120 BPM pulses (alternate integer microsecond intervals to approximate 20,833⅓ µs), jitter, duplicate pulses, outliers, clock loss, wrap, reacquisition at 60 BPM and transport messages. Require continuous phase, stable median rate, correct source flag and exact timeout boundary.

Test exact threshold ties directly in musical ticks and allow one control update of sampling delay end-to-end. At 30 and 300 BPM test integer timestamp alternation and ±1.3 ms receive jitter. Cover all control bins, endpoint clipping, noise inside hysteresis, large knob jumps, encoder polarity and saturation, and MIDI queue overflow followed by reacquisition.

Clamp each summed control to [0,1] before mapping. For timing, accumulate integer microseconds per constant-tempo span and convert the span as a whole. At a rate change, fold that span into elapsed musical ticks once. This avoids accumulated per-update rounding at ties. At each update, process clock events in timestamp order before taking the new control snapshot. At the sampled gate edge, apply the new bit depth, evaluate the old trajectory, then transition and emit. A missing interval at boot or timeout always starts fresh acquisition.
# Patch adapter and OLED

After native core acceptance, add firmware/main.cpp and a firmware/Makefile targeting the original DaisyPatch class. Initialize both DAC channels to zero before starting control processing. Use the libDaisy 48 kHz audio callback with 48-frame blocks as a 1 kHz control interrupt. Clear every audio channel. Read both gate levels once per block, including falling edges. Pulses spanning a full sampling interval must be detected. Route envelope 1 to CV OUT 1 and envelope 2 to CV OUT 2, nominal 0–5 V. The dedicated DACs can hold sustain indefinitely. The original Patch codec paths are AC-coupled.

Start ADC, wait for fresh conversions and prime the filters and bins from the actual panel values before accepting the startup gate. Use a 10 ms one-pole smoothing time constant. Then process the four summed knob/CV inputs at control rate and debounce the encoder at its configured update rate. Give the callback sole ownership of the core and DAC writes. Timestamp MIDI clock at reception, forwarding only timestamped F8 events via a bounded single-producer/single-consumer queue. Verify the pinned UART implementation delivers individual real-time events interleaved with other MIDI data. Avoid treating a batch drained after an OLED refresh as simultaneous arrivals. On overflow drop the affected interval history and reacquire. Keep rendering, formatting, blocking SPI transfers and allocation outside interrupts.

## Screen contract

Use a fixed status line at y=0–9 in a 6-pixel character cell (e.g. “32b EXT 120BPM 48Hz”, rounded integer BPM and MIDI ticks/s). Both scopes share a horizontal time axis. Use y=12–36 for voice 1 and y=39–63 for voice 2, with 8 pixels at left for channel labels and 120 columns of rolling history. Top means 4095 and bottom means 0. Collect min/max of actual emitted DAC codes per 10 ms column so a short envelope peak survives decimation. Show the last 1.2 seconds, newest at right. Render at 25 Hz; publish completed columns to foreground via bounded SPSC storage with sequence numbers and blank any missed columns. Copy tempo and depth coherently with each column. UI delays must never stall gates or DAC updates.

Test the display mapper on host with silence, full scale, one-column spikes, wraparound and distinct traces. Check the longest header (32b EXT 300BPM 120Hz) fits and every plotted pixel lies inside its channel. Check pin routing, steady DC sustain, scope direction, step voltages, gate latency and MIDI unplug/replug on Matt's board after artifact handoff.


## Adapter details from the pinned driver

Read gate_input[i].State() for logical polarity. Use Font_6x8. Capture raw System::GetTick() in both interrupt contexts. Subtract unsigned timer counts before conversion with System::GetTickFreq(), carrying fractional microseconds across blocks. System::GetUs() divides a wrapping hardware count before returning it. Test raw wrap in the adapter and discard stale MIDI seeds on timeout.

Reinitialize the Patch MIDI UART before starting RX with its default DMA-capable buffer and rx_buffer_size=8. Use StartReceiveRt and timestamp only timing clocks at callback entry. At MIDI wire speed a four-byte half-buffer spans 1.28 ms, less than the shortest supported clock interval. This bounds batching error if IRQ service meets its deadline. Keep both ISR paths bounded; check dense continuous traffic, no overrun, 1 ms control deadline, and UART-error restart with midi.Listen() in foreground. Drain other queued messages there. Use a 16-entry timestamp queue and invalidate acquisition on overflow. Keep gate output low. Use the supplied Type A TRS MIDI connection.

Use a thin proposed PatchIo interface for reading panel state, emitting both DAC codes and presenting the monochrome framebuffer. Plug a recording fake into native tests. The MIDI adapter forwards raw real-time status bytes and timestamps to a pure byte filter; only F8 changes clock state. Use acquire/release synchronization on queue indices. No allocation, formatting or printf in the callback. Test bounded work and correct time ordering when a UART event arrives during a callback snapshot.
# Execution handoff

1. Create the native test target, clock, quantizer and two-voice engine described in [01](01-envelope-and-clock.md). Run `make test` and repeat with undefined-behavior sanitization. Use synthetic timestamps with no wall-clock sleeps. Record failing vectors before fixing regressions.
2. Add a pure display mapper and test the [02](02-patch-and-display.md) bounds and signal traces. Share the tested core sources between native and ARM builds. The native target must work without libDaisy or an ARM toolchain.
3. On the Spark, fetch the [official Arm GNU Toolchain 14.3.Rel1 aarch64 Linux archive](https://developer.arm.com/-/media/Files/downloads/gnu/14.3.rel1/binrel/arm-gnu-toolchain-14.3.rel1-aarch64-arm-none-eabi.tar.xz), verify its published checksum, extract under `~/opt` and prepend its bin directory to PATH. Record `arm-none-eabi-g++ --version`. During implementation add git submodules `vendor/libDaisy` at d74d16d43e4b3079725552ea9bbabc0114292ce7 and `vendor/DaisySP` at 2c72eaf9eac5fc0dca1919d65d606da907832618. A clean checkout uses `git submodule update --init --recursive`. The envelope core needs no DaisySP linkage. Proposed root `make firmware` must build libDaisy, then invoke the adapter Makefile with the absolute submodule path. Set TARGET=chiptuneadsr, add the core include path and use unique source basenames. Use the default BOOT_NONE internal flash linker script (128 KiB). This image replaces an existing bootloader if installed; identify the artifact type on handoff.
4. Run `make firmware` and `arm-none-eabi-size firmware/build/chiptuneadsr.elf`. Require a nonempty ELF and BIN and record size, pinned dependency, compiler version, commit and BIN checksum. Repeat from a clean build directory and compare BIN hashes. Review the map against the pinned linker script. Deliver those artifacts and physical test instructions to Matt. Host and cross-build results can establish handoff readiness independently of access to a module.
5. Only Matt flashes hardware. For bench acceptance patch each CV output to a scope, hold the first gate and pulse the second, then reverse. At 120 BPM with a quarter-note attack and 2 bits, measure the four nominal levels (0, 1.67, 3.33, 5 V) and 0.5 s attack. Record measured zero and full scale separately on both jacks; compare intermediate levels to one-third and two-thirds of each measured span. Rev 8 labels CV OUT 1 differently despite matching component values. Check a held intermediate sustain, shortened gate, retrigger, depth sweep and clock disconnect during release. Compare both OLED traces to the jacks. Confirm response while redrawing and check fast MIDI interleaved with other traffic. Matt can restore his previous known-good image if bench acceptance fails.

All paths and commands above for native tests and firmware are proposed. No image, test suite or firmware exists at planning time. Calibration, independent editor pages, audio processing and saved presets are outside v0.

## Evidence for the future implementation PR

Follow [mpcboy](https://github.com/mattsp1290/mpcboy)'s native tests and benchmark structure. Proposed root targets are `make test`, `make sanitize` (ASan and UBSan), `make bench` (report worst and median cost for both voices plus quantizer at 2 and 32 bits), and `make evidence`. Use the same C++14 core with exceptions and RTTI disabled on both targets. The benchmark records host performance; Matt measures the 1 ms deadline on board.

Have the native harness feed raw F8, FA, FC and interleaved data to the clock-byte filter, including missing clocks after Stop and fresh clocks without Start. Record CSV timestamps and both DAC codes for an overlapping gate sequence at 2 and 32 bits, plot the traces to PNG, and export a pixel-exact PNG of the fake 128×64 framebuffer using the same renderer as hardware. Check trace labels, status text and the four coarse levels before attaching evidence to the future PR. Report link-map flash and static RAM use separately. Physical tests remain release blockers until Matt records his results. For Matt only, from the future project root with the BOOT_NONE image verified and the board in ROM DFU mode: `make -C firmware LIBDAISY_DIR="$PWD/vendor/libDaisy" program-dfu`.

For the future implementation, review the host and board changes in two passes with Opus, Sol and agy. Include review dispositions with build evidence.
Matt requests a dual ADSR for the original Electrosmith Daisy Patch. Gate 1 and 2 independently trigger voices. Encoder selects 32 down to 2 bits. MIDI timing clock and bit depth determine ticks per step. Top four controls are A/D/S/R. OLED shows two scopes, depth and BPM/tick rate. Decide outputs, stepping, shared controls, ranges and unplugged behavior. Plan native tests for all timing and level logic. Only Matt may flash. No implementation, device access, tmux, contact, PR or main push. Work in /home/punk1290/git/chiptuneadsr. Initial main 7ebafdad81495a4232515f737e88eb733fc95f08 has LICENSE and README.md:2, no firmware, build, tests or previous users. Initial tracked/untracked inventory clean. Inferred no active users, compatibility needs or flags. Host gcc/g++/make/cmake/python3 available on aarch64; no ARM compiler/libDaisy/DaisySP reported. Check ../daisy-patch-notes/daisy-patch-reference.md if present. Official libDaisy src/daisy_patch.cpp, MIDI Association Summary of MIDI 1.0 Messages, Doepfer A-140 manual establish hardware, 24 PPQN and ADSR behavior.

Late workspace input: read REQUIREMENTS-ADDENDUM.md in the plan directory for the toolchain, dependency, verification, artifact and review constraints. Companion reference now available on Spark at /home/punk1290/git/daisy-patch-notes/daisy-patch-reference.md. Sections 1.3, 2.2–2.6 and 8 corroborate routing and identify a full-scale marking discrepancy. Use measured spans for Matt's board checks. Matt's instruction to choose sensible product defaults applies.
# Requirements addendum from Praccy

- Pin libDaisy and DaisySP as git submodules at a known commit.
- The Spark has no arm-none-eabi toolchain. The plan should install an aarch64-host Arm GNU toolchain (for example, the official Arm or xPack aarch64 Linux release) user-locally under `~/opt`, with no sudo. Record the version, and keep both the firmware build and the host test build as single make targets.
- Keep the logic in plain C++ with no libDaisy calls: the envelope state machine, the 32-to-2-bit quantizer, the MIDI clock to ticks-per-step math, knob and encoder mapping, and gate edge detection. Unit test it on the host, including retrigger during release, a gate shorter than attack, sustain at 0 and at 1, exactly 2 bits and exactly 32 bits, and clock start, stop, and jitter. Feed raw MIDI bytes 0xF8, 0xFA and 0xFC into the parser.
- Render envelopes to CSV or WAV and plot them to PNG for the PR. Put a thin hardware layer behind an interface. Draw the OLED into a fake 128x64 framebuffer and snapshot it to PNG, showing two scopes, the bit depth and BPM.
- The firmware must compile and link, and the PR reports flash and RAM usage. No allocation and no printf in the audio callback.
- Use Matt's mpcboy repo as the model: a sanitizer build, a benchmark, and device checks listed as release blockers.
- Interview questions for Matt, only ones it truly can't default, written to `QUESTIONS.md` with status blocked: CV outs versus audio outs, time ranges for the curves, what happens with no MIDI clock, and whether the bit depth quantizes the envelope, the audio, or both. It should suggest a default for each.
- The review tier is large: two passes with Opus, Sol and agy. Astra doesn't fill Sol's seat.
- The final deliverable includes the exact flash command, for example `make program-dfu`, plus an on-device checklist for Matt. Device behavior stays unverified until he reports back.

Fold these requirements into the chiptuneadsr v0 plan. This session is still planning only: push the feature branch, with no PR and no implementation yet.
