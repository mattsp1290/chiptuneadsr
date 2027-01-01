# Research sources

A dual ADSR contains two independently gated control-voltage trajectories. Each gate starts an attack to peak, followed by decay to a sustain level. Sustain lasts while the gate stays high. Removing the gate releases the current level toward zero. Patch these voltages to VCAs for loudness or to filters for timbre. [Doepfer A-140 manual](https://www.doepfer.de/a100_man/A140_man.pdf) and [dual module](https://doepfer.de/a1402.htm).

The original Patch has separate gate and DAC channel pairs, one encoder and four summed controls. libDaisy initializes both DAC channels for 12-bit polling and provides the 128×64 OLED and UART MIDI. The board's AC coupling makes the audio outputs unsuitable for indefinite DC sustain. [Electrosmith pinout](https://daisy.nyc3.cdn.digitaloceanspaces.com/products/patch/patch_databrief.pdf), [board initialization](https://github.com/electro-smith/libDaisy/blob/d74d16d43e4b3079725552ea9bbabc0114292ce7/src/daisy_patch.cpp), [coupling discussion](https://community.daisy.audio/t/more-than-two-cv-outputs/3514) and [MIDI receive API](https://github.com/electro-smith/libDaisy/blob/d74d16d43e4b3079725552ea9bbabc0114292ce7/src/hid/midi.h).

MIDI Timing Clock is the System Real-Time byte F8 at 24 pulses per quarter note. A 120 BPM source produces 48 pulses per second. [MIDI Association message summary](https://midi.org/summary-of-midi-1-0-messages).

The companion reference appeared during planning at /home/punk1290/git/daisy-patch-notes/daisy-patch-reference.md. Sections 1.3, 2.2–2.6 and 8 informed gate polarity, TRS Type A, font choice and the full-scale measurement on each jack. The [Rev 8 schematic](https://daisy.nyc3.cdn.digitaloceanspaces.com/products/patch/ES_Daisy_Patch_Rev8.pdf) and nominal voltage spec disagree on one label.
