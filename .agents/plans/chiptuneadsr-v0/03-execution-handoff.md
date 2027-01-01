# Execution handoff

1. Create the native test target, clock, quantizer and two-voice engine described in [01](01-envelope-and-clock.md). Run `make test` and repeat with undefined-behavior sanitization. Use synthetic timestamps with no wall-clock sleeps. Record failing vectors before fixing regressions.
2. Add a pure display mapper and test the [02](02-patch-and-display.md) bounds and signal traces. Share the tested core sources between native and ARM builds. The native target must work without libDaisy or an ARM toolchain.
3. On the Spark, fetch the [official Arm GNU Toolchain 14.3.Rel1 aarch64 Linux archive](https://developer.arm.com/-/media/Files/downloads/gnu/14.3.rel1/binrel/arm-gnu-toolchain-14.3.rel1-aarch64-arm-none-eabi.tar.xz), verify its published checksum, extract under `~/opt` and prepend its bin directory to PATH. Record `arm-none-eabi-g++ --version`. During implementation add git submodules `vendor/libDaisy` at d74d16d43e4b3079725552ea9bbabc0114292ce7 and `vendor/DaisySP` at 2c72eaf9eac5fc0dca1919d65d606da907832618. A clean checkout uses `git submodule update --init --recursive`. The envelope core needs no DaisySP linkage. Proposed root `make firmware` must build libDaisy, then invoke the adapter Makefile with the absolute submodule path. Set TARGET=chiptuneadsr, add the core include path and use unique source basenames. Use the default BOOT_NONE internal flash linker script (128 KiB). This image replaces an existing bootloader if installed; identify the artifact type on handoff.
4. Run `make firmware` and `arm-none-eabi-size firmware/build/chiptuneadsr.elf`. Require a nonempty ELF and BIN and record size, pinned dependency, compiler version, commit and BIN checksum. Repeat from a clean build directory and compare BIN hashes. Review the map against the pinned linker script. Deliver those artifacts and physical test instructions to Matt. Host and cross-build results can establish handoff readiness independently of access to a module.
5. Only Matt flashes hardware. For bench acceptance patch each CV output to a scope, hold the first gate and pulse the second, then reverse. At 120 BPM with a quarter-note attack and 2 bits, measure the four nominal levels (0, 1.67, 3.33, 5 V) and 0.5 s attack. Record measured zero and full scale separately on both jacks; compare intermediate levels to one-third and two-thirds of each measured span. Rev 8 labels CV OUT 1 differently despite matching component values. Check a held intermediate sustain, shortened gate, retrigger, depth sweep and clock disconnect during release. Compare both OLED traces to the jacks. Confirm response while redrawing and check fast MIDI interleaved with other traffic. Matt can restore his previous known-good image if bench acceptance fails.

All paths and commands above for native tests and firmware are proposed. The future implementation supplies the image and test suite. Calibration, independent editor pages, audio processing and saved presets are outside v0.

## Matt’s on-device release checklist

Record the build commit, board revision if known, and the observed result for each item. All items are pending until Matt tests the image.

- [ ] Measure the low and high voltages on each CV jack. At two bits verify the intermediate levels divide its measured span into thirds.
- [ ] At 120 BPM verify a quarter-note attack takes 500 ms. On a scope, the two-bit transitions should occur near 83, 250 and 417 ms after gate rise.
- [ ] Hold each gate in turn while pulsing the other. Check independent sustain, early release and retrigger during release.
- [ ] Boot without MIDI, connect a known tempo, then disconnect mid-release. Verify continued motion, the displayed tempo and the INT/EXT transitions.
- [ ] Sweep the encoder across 2–32 bits. Compare both displayed traces with their jacks while the display refreshes and MIDI traffic is active. Verify control processing meets its 1 ms deadline.

## Evidence for the future implementation PR

Follow [mpcboy](https://github.com/mattsp1290/mpcboy)'s native tests and benchmark structure. Proposed root targets are `make test`, `make sanitize` (ASan and UBSan), `make bench` (report worst and median cost for both voices plus quantizer at 2 and 32 bits), and `make evidence`. Use the same C++14 core with exceptions and RTTI disabled on both targets. The benchmark records host performance; Matt measures the 1 ms deadline on board.

Have the native harness feed raw F8, FA, FC and interleaved data to the clock-byte filter, including missing clocks after Stop and fresh clocks without Start. Record CSV timestamps and both DAC codes for an overlapping gate sequence at 2 and 32 bits, plot the traces to PNG, and export a pixel-exact PNG of the fake 128×64 framebuffer using the same renderer as hardware. Check trace labels, status text and the four coarse levels before attaching evidence to the future PR. Report link-map flash and static RAM use separately. Physical tests remain release blockers until Matt records his results. For Matt only, from the future project root with the BOOT_NONE image verified and the board in ROM DFU mode: `make -C firmware LIBDAISY_DIR="$PWD/vendor/libDaisy" program-dfu`.

For the future implementation, review the host and board changes in two passes with Opus, Sol and agy. Include review dispositions with build evidence.

Sol owns its review seat in both passes. Astra is ineligible for that seat.
