# Receive audio comes from Local DSP on the Kiwi I/Q Stream, not from the Kiwi's own audio

We take the Remote Receiver's I/Q Stream and demodulate it with WDSP (the library Lyra uses) on the listener's machine. That way every Remote Receiver sounds like the listener's own radio, and the console's filter, AGC, noise-reduction and notch controls act on Local DSP. The Kiwi's AGC is turned off and run at manual gain so the two AGCs do not fight. The panafall is fed from the Waterfall Stream, because the I/Q Stream is only about 12 kHz wide. Tuning, waterfall zoom and the noise blanker stay Station-side Controls. The Kiwi's blanker runs on the channel's I/Q before its passband filter, set per connection (`SET nb`), so it still works in I/Q mode; it stays on the Station side because it acts before the passband filter the Kiwi applies, which Local DSP cannot reach. (An earlier version said the blanker needs the Kiwi's wideband signal; the KiwiSDR source shows it works on the narrow channel.)

## Considered Options

- **Kiwi demodulates; console buttons are mapped to Kiwi commands.** Simpler and lower bandwidth, but the sound depends on each station's firmware and settings, and Lyra's DSP goes unused.
- **Local DSP only, including the panafall from I/Q.** Rejected because a 12 kHz panafall is too narrow to be useful.

## Scope

This decision is why only KiwiSDR is supported; see ADR 0002.
