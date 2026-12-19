# A face's main dial tunes the SDR program

The user wants to tune from the Rack as well as from the radio: turning the main dial on any face should move the Home Radio. The dial does not move the Master VFO or the Kiwis itself. It sends TCI `vfo:0,0,<hz>;` to the SDR program, and the Master VFO moves only when the SDR program reports its new frequency, exactly as when the user turns the radio's own knob. So the SDR program stays the one source of the frequency (ADR 0003), the Kiwis never sit on a frequency the radio is not on, and the two directions cannot fight: the dial only sends, and everything shown follows what the radio reports.

While the dial spins, the face adds each step to the frequency it last asked for (held for 0.6 s) rather than to an older report, so reports that arrive mid-spin neither pull the readout back nor lose steps. The engine sends at most 20 `vfo` commands a second and never drops the last one.

The dial is locked while keyed, because a retune would put a jump in every Recording and move the transmitter mid-Over, and while the radio is disconnected or has not sent its frequency.

## Considered Options

- **The dial moves the Master VFO directly, and the radio is told afterwards.** Rejected: two sources of the frequency, and a moment where the Kiwis are on a frequency the radio is not.
- **Only the Solo face's dial tunes.** Rejected: there is one radio, so every face's dial means the same thing.
