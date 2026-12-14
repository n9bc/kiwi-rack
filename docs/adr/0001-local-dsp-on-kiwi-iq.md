# Receive audio comes from Local DSP on the Kiwi I/Q Stream, not from the Kiwi's own audio

We take the Remote Receiver's I/Q Stream and demodulate it with WDSP (the library Lyra uses) on the listener's machine. That way every Remote Receiver sounds like the listener's own radio, and the console's filter, AGC, noise-reduction and notch controls act on Local DSP. The Kiwi's AGC is turned off and run at manual gain so the two AGCs do not fight. The panafall is fed from the Waterfall Stream, because the I/Q Stream is only about 12 kHz wide. Tuning, waterfall zoom and the noise blanker stay Station-side Controls, because impulse blanking needs the wide signal that only the Kiwi has.

## Considered Options

- **Kiwi demodulates; console buttons are mapped to Kiwi commands.** Simpler and lower bandwidth, but the sound depends on each station's firmware and settings, and Lyra's DSP goes unused.
- **Local DSP only, including the panafall from I/Q.** Rejected because a 12 kHz panafall is too narrow to be useful.

## Scope

This decision is why only KiwiSDR is supported; see ADR 0002.
