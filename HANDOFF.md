# Handoff: Nice Rack

Read `CONTEXT.md` (glossary: use these terms exactly) and every file in `docs/adr/` before writing code. This file is the build brief; the ADRs say why.

## What it is

Nice Rack is a companion app: a Rack of six Front Ends that runs beside the user's SDR program (Lyra first, any program with a TCI server later). Each Front End is a full receiver on a different public KiwiSDR. All six follow the Home Radio's frequency, mode and filter width, which the SDR program publishes over TCI. The main use is the Audio Check: the user transmits, and the Rack records how each distant KiwiSDR heard it, so they can tune their transmit audio.

## Version 1 scope

- **Receivers:** KiwiSDR only (ADR 0002). One Kiwi Channel per Remote Receiver: no two Front Ends ever hold the same one (ADR 0004).
- **Client name:** every connection identifies itself to the Station with the user's callsign, `clientName` in rack.json (`SET ident_user=<clientName>`, `KA0XYZ` until the user sets it), which also satisfies Kiwis that ask for a name or callsign before listening. Remote Receivers that need a password are skipped: never chosen as a Stand-in, and a Favorite that needs one is treated as unavailable.
- **Audio path:** Kiwi I/Q Stream, demodulated on the user's machine by WDSP (ADR 0001). The Rack bundles its own WDSP build; it does not borrow the SDR program's. The Kiwi's AGC is off, at manual gain. Local DSP AGC is fixed at medium on all six Front Ends (ADR 0007). The panafall is fed from the Kiwi Waterfall Stream. Tuning, zoom and the noise blanker are Station-side Controls.
- **Master VFO:** set only by the SDR program over TCI (`vfo`, `dds`, `modulation`, `rx_filter_band`, `trx`). Front Ends do not tune on their own (ADR 0003); a face's main dial asks the SDR program to retune with TCI `vfo:0,0,<hz>;`, and the Master VFO moves only when the SDR program reports it back (ADR 0013). The dial is locked while keyed or while the radio is away. Every VFO move retunes every Kiwi, so each Kiwi's real frequency always matches the Home Radio. While the knob spins, each Kiwi gets the latest frequency at most 20 times a second, and the final one is never dropped.
- **Modes:** USB, LSB, CW and AM only. Any other mode leaves every Front End on its last setting and shows "mode not supported". In CW, tune the Kiwi from the carrier (`dds`), not from `vfo` (which includes the CW pitch in Lyra), and take the sideband from the sign of the `rx_filter_band` edges (Lyra sends plain `CW` for both by default).
- **During an Over (ADR 0003):** VFO changes are held while `trx` is on and applied after unkey, so no Recording has a retune in it. When the user works split, the Kiwis tune to the transmit frequency while keyed; if that cannot be done, the Rack shows a "split is on" warning.
- **Station choice (ADR 0009):** each Front End has a Favorite. If the Favorite is full, offline, needs a password, or times out, use a Stand-in. Full rules are in ADR 0009.
- **Audition mode (ADR 0012):** find the best six of up to 50 Kiwis for the current frequency by listening to each for about 3.5 seconds, at most 8 at a time (about 30 seconds for 50), and releasing it at once. Never holds 50 open. Fills only Auto Front Ends; a pinned Favorite stays. Runs when the user presses Audition, or on a band change (at most once per 15 minutes per band), never during an Over.
- **Connections:** every powered-on Front End stays connected while the Rack is open, because connecting on demand would miss the start of an Over (ADR 0004). Never reconnect to a station that timed the user out. Powered Off releases the channel at once, with no Stand-in. Muted keeps the connection and keeps recording.
- **Listening:** Solo (one Front End heard) by default. Split Listening is optional: the Home Radio (TCI `audio_start` RX audio) in one ear and one Front End in the other. There is a mute on each Front End. A Rack-wide **Mute on TX** toggle (off by default) silences all Front End audio while the Home Radio is transmitting, so the delayed remote audio does not distract the user while talking; recording carries on either way.
- **Recording:** a record button on any Front End arms it, and it stays Armed until pressed again. Recording starts on key-up (TCI `trx`) and ends at unkey plus about 2 seconds of tail. `trx` caused by TUNE is ignored. All powered-on Front Ends record. Afterwards, each Recording is tested against the Hearing rule (ADR 0005): Hearing Receivers' files stay in the Over's folder; the rest move to its `Not heard` subfolder and are deleted after 24 hours. Noise reduction and notch are off while recording and restored afterwards (ADR 0007). There is no transmit reference file in version 1.
- **Files (ADR 0006):** WAV in `~/Lyra/Rack` (a sibling of Lyra's recordings folder, never inside it). One folder per Over, named `YYYY-MM-DD_HHMMSSZ_<freq>kHz`. Each file is named for its Remote Receiver: the name the user gave the Favorite, otherwise the Station's own name, with unsafe characters removed. Beside each WAV, a JSON info file.
- **Playback:** inside the Rack, one file by default; optionally a second file in the other ear.
- **SDR program disconnected:** if the SDR program closes or TCI drops, the Rack keeps running and receiving on the last Master VFO, shows a "Radio disconnected" indicator, and resumes following when TCI returns.
- **Platform:** the Rack runs beside the SDR program on the same computer, on macOS and Windows (ADR 0008). It relies only on standard TCI. Extras from the user's custom Lyra are optional and detected by probing, never required.
- **Front End graphics (ADR 0011):** each Front End looks exactly like the user's Lyra today. On the Mac they reuse the Observatory console's SwiftUI and Metal code from the `macos-port` branch of n9bc/Lyra-SDR-cpp (spectrum, waterfall, S-meter, controls, theme), fed with Kiwi data through its `SpectrumSource` interface. On Windows they come later and reuse upstream Lyra's Qt spectrum and waterfall code.
- **Record button:** every Front End shows a clear, prominent record button that arms the Rack. Its state is obvious at a glance: distinct looks for disarmed, Armed, and recording an Over.
- **VFO logo:** the Hermanati seal is printed on each Front End's main tuning knob and turns with it, as in Lyra's Front Panel (`frontend/assets/logos/hermanati-seal.png`).
- **Architecture (ADR 0010):** one engine process does the Kiwi connections, WDSP, TCI and recording, and offers a local connection that the Front Ends plug into.
- **Licence:** GPL-3.0-or-later (see `LICENSE`).

## Hearing rule (ADR 0005)

- Measure on the Kiwi's I/Q before AGC, inside the Home Radio's filter width, after the local shift. Never on audio after AGC.
- Noise: the median power over the 2 seconds before key-up, from a rolling pre-roll buffer.
- Signal: the 90th percentile of 100 ms frames during the Over, offset by that Kiwi's measured delay.
- Hearing Receiver: signal at least 15 dB over noise (adjustable).
- Flag in the info file, never decide silently: noise unreliable (QRM or a previous Over's tail in the noise window), and clipping (the Kiwi converts to 16-bit with no saturation step, so a strong signal at fixed manual gain can clip).

## Info file per Recording

JSON beside each WAV: Remote Receiver name, Kiwi address, Favorite or Stand-in, distance in miles, Kiwi frequency, local offset, mode, filter, manual gain, measured delay, noise, signal, SNR, threshold, Hearing result, flags (noise unreliable, clipping, dropouts).

## Testing

- Record real Kiwi I/Q once and replay it through a fake Kiwi server, so tests need no public station.
- A scripted fake TCI server plays the radio: VFO moves, mode changes, key and unkey, split, TUNE, fast re-keys, and the connection dropping mid-Over.
- Synthetic signals at known SNR test the Hearing rule.

## After version 1

- Add a TCI arm command to the user's custom Lyra (so Lyra's record button arms the Rack) and offer it upstream. Follow Lyra's existing `lyra_*` extension commands.
- Add a TCI transmit-audio output to Lyra, giving each Over a transmit reference file, and offer it upstream.

## Open

- **Engine language.** Recommended: C++, shared by Mac and Windows, linking WDSP directly, the same as Lyra's core. Not yet decided.
- **Windows Front Ends.** Timing and scope to be decided after the Mac Front Ends work.

## Verified facts

Checked on 14 December 2026 against the KiwiSDR server source, kiwiclient, upstream Lyra and the user's `macos-port` branch of Lyra.

- **Kiwi I/Q rate:** 12 kHz in the 4, 8 and 14 channel modes; 20.25 kHz only in the 3 channel mode. The server sends the exact rate once (`MSG sample_rate`); read it, never hard-code it, and correct for drift as kiwiclient does. Usable passband about ±6 kHz.
- **Kiwi AGC off in I/Q mode:** yes, `SET agc=0 ... manGain=N`. The Kiwi's passband filter still applies; I/Q is never compressed (about 384 kbit/s per Front End).
- **Keepalive:** send `SET keepalive` about once a second or the Kiwi drops the connection.
- **Timeouts:** the inactivity timer resets only on a frequency, mode or zoom change. Separate signals: `inactivity_timeout`, `ip_limit` (24 hour per-IP limit), `kiwi_kick`, `too_busy`, `redirect`.
- **Waterfall:** uses no extra channel only when opened with the same URI timestamp as the sound stream. Some Kiwis have no waterfall; treat that as a normal state.
- **Directory:** kiwisdr.com/public carries `snr`, `users`, `users_max`, `gps` and `offline` per station as HTML comments; no official JSON. The SNR is a whole-band figure.
- **GPS timestamps and RSSI** are in every I/Q packet, but a Station can switch the timestamps off.
- **Lyra TCI:** pushes `vfo`, `modulation`, `rx_filter_band` and `trx` changes to every client unasked. TCI is off by default (port 40001, bound to 127.0.0.1). RX audio is float32 at a rate shared by all clients: read it from each frame header and never send `audio_samplerate`. While keyed, the RX audio is silent (or carries the monitor audio when MON is on).
- **Lyra's recordings folder:** Lyra counts every file under `~/Lyra/Recordings`, subfolders included, against a cap (5,120 MB by default) and refuses to record past it. That is why the Rack saves to `~/Lyra/Rack`.
