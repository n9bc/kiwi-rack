# Station selection rules

Each Front End has a Favorite. It uses a Stand-in when the Favorite is full, offline, needs a password, or has timed the user out.

- **One Front End per Remote Receiver.** The Rack refuses a Favorite another Front End already has, and Stand-in candidates exclude every Remote Receiver another Front End holds.
- **Choosing a Stand-in.** From the public KiwiSDR directory (cached, polled rarely), take free stations within 300 miles of the Favorite (adjustable) that need no password. Rank them by the directory's SNR, which is a whole-band figure, then confirm the best with a few seconds of live listening on the Master VFO before committing.
- **Good and degraded.** A Stand-in counts as degraded when its measured SNR on the Master VFO stays below 10 dB for 30 seconds (both adjustable). The Favorite counts as free when its `/status` shows an open channel. The Front End returns to the Favorite only when both are true.
- **No switching during an Over.** A station change waits until the Over and its tail have ended.
- **Out of coverage.** When a Remote Receiver cannot receive the Master VFO's frequency, its Front End is Out of coverage: it sits idle, gets no Stand-in, and is left out of the Hearing test.
- **Timeouts.** A Station that timed the user out (`inactivity_timeout`, `ip_limit` or `kiwi_kick`) is never reconnected to; the Front End moves to a Stand-in.
- **Frequency offsets.** Some Kiwis report a frequency offset (for converters); remove it before tuning.

These rules exist because, without them, two Stand-ins could pick the same Kiwi, a Front End could flap between Favorite and Stand-in, and a switch mid-Over would ruin that Over's Recordings.
