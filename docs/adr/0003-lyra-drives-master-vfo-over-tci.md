# The SDR program sets the Master VFO over TCI

The Rack follows the user's own radio: the SDR program (Lyra first) publishes its VFO over TCI, and every Front End retunes its Remote Receiver to that frequency. Front Ends do not set the frequency themselves, so the Rack always answers "how does my frequency sound elsewhere". TCI stays on the local network, as Lyra's README warns against exposing it to the internet.

The Master VFO does not move during an Over: VFO changes that arrive while `trx` is on are held and applied after unkey, because a retune would put a jump in every Recording. When the user works split, the transmit frequency differs from the receive VFO the Rack follows, so every Over would come back not heard; while keyed, the Kiwis tune to the transmit frequency, or, where that cannot be read, the Rack shows a "split is on" warning.

## Considered Options

- **Any Front End sets the Master VFO.** Rejected for now; it can be added later as a second source. (ADR 0013 lets a face's main dial tune the SDR program instead, which keeps it the one source.)
