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
