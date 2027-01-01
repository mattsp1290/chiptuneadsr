# chiptuneadsr
An ADSR firmware for the Electrosmith Daisy Patch for use with chiptune eurorack voices

For the original Daisy Patch. Each gate drives its matching CV output. CTRL 1–4 set attack, decay, sustain and release, captured at gate rise. Turn the encoder clockwise for finer amplitude steps. MIDI clock sets the tempo. The internal clock starts at 120 BPM and retains the last tempo after disconnect.

Run `make test sanitize bench` with GCC on Linux. To regenerate the CSVs, plots and 128×64 OLED snapshots, install matplotlib and Pillow and run `make evidence`.

Run `git submodule update --init --recursive`, install Arm GNU Toolchain 14.3.Rel1 and run `make -j firmware`. The build uses the compiler on PATH or the aarch64 distribution under ~/opt. The ELF, map and BOOT_NONE internal-flash BIN are in `firmware/build/`. The image replaces any existing internal-flash bootloader. Physical acceptance is pending. Follow the [bench checklist](.agents/plans/chiptuneadsr-v0/03-execution-handoff.md#matt’s-on-device-release-checklist).
