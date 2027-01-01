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

Apply the 10 ms filter once. Feed it polarity-corrected normalized ADC values with the board filter at unity gain and prime from a settled conversion.
