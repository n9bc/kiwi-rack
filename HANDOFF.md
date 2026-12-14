# Handoff: KiwiSDR Rack for Lyra

Read `CONTEXT.md` (glossary: use these terms exactly) and every file in `docs/adr/` before writing code. This file is the build brief; the ADRs say why.

## What it is

A Rack of six Front Ends (the user's own control surfaces, built separately from Lyra). Each Front End is a full receiver on a different public KiwiSDR. All six follow the Home Radio's frequency, mode and filter width, which Lyra publishes over TCI. The main use is the Audio Check: the user transmits, and the Rack records how each distant KiwiSDR heard it, so they can tune their transmit audio.

## Version 1 scope

- **Receivers:** KiwiSDR only (ADR 0002). One Kiwi Channel per station, with a visible client name (ADR 0004).
- **Audio path:** Kiwi I/Q Stream, demodulated on the user's machine by WDSP (Lyra's DSP). The Kiwi's AGC is off, at manual gain. The panafall is fed from the Kiwi Waterfall Stream. Tuning, zoom and the noise blanker are Station-side Controls (ADR 0001).
- **Master VFO:** set only by Lyra over TCI (`vfo`, `modulation`, `rx_filter_band`). Front Ends do not tune on their own (ADR 0003). When the VFO moves inside the current I/Q passband, shift locally; retune the Kiwi only when it leaves it.
- **Station choice:** each Front End has a Favorite. If the Favorite is full, offline or times out, use a Stand-in: the free KiwiSDR with the best signal within 300 miles of the Favorite (adjustable; miles throughout). Keep the Stand-in while its signal is good; go back to the Favorite when the Stand-in degrades and the Favorite is free. Never reconnect to a station that timed the user out.
- **Connections:** every powered-on Front End stays connected while the Rack is open. Powered Off releases the channel at once, with no Stand-in. Muted keeps the connection and keeps recording.
- **Listening:** Solo (one Front End heard) by default. Split Listening is optional: the Home Radio (TCI `audio_start` RX audio) in one ear and one Front End in the other. There is a mute on each Front End, and nothing mutes automatically on transmit.
- **Recording:** a record button on any Front End arms it, and it stays Armed until pressed again. Recording starts on key-up (TCI `trx`) and ends at unkey plus about 2 seconds of tail. All powered-on Front Ends record. Afterwards, keep only the Hearing Receivers: 15 dB over their pre-key noise by default, adjustable (ADR 0005). Noise reduction and notch are off while recording and restored afterwards (ADR 0007). There is no transmit reference file in version 1.
- **Files:** WAV, one folder per Over under `Lyra/Recordings/Rack` in the home folder. The folder is named with date, 24-hour time and frequency, and each file is named for its Kiwi station (ADR 0006).
- **Playback:** inside the Rack, one file by default; optionally a second file in the other ear.
- **Lyra disconnected:** if Lyra closes or TCI drops, the Rack keeps running and receiving on the last Master VFO, shows a "Lyra disconnected" indicator, and resumes following Lyra when TCI returns.
- **Platform:** the Rack runs beside Lyra on the same computer, on macOS (the user's custom Lyra) and Windows (upstream Lyra). Rely only on upstream TCI. Custom-build extras are optional and detected at runtime (ADR 0008).
- **Licence:** GPL-3.0-or-later.

## After version 1

- Add a TCI arm command to the user's custom Lyra (so Lyra's record button arms the Rack) and offer it upstream.
- Add a TCI transmit-audio output to Lyra, giving each Over a transmit reference file, and offer it upstream.

## Open

- **Front Ends' technology is unknown.** They are being built in another session on the user's Mac. Read them before choosing how they talk to the Rack engine.

## Facts to verify before building on them

- The Kiwi I/Q sample rate (about 12 kHz; some setups about 20 kHz), and that I/Q mode allows the Kiwi's AGC to be turned off with manual gain set. Check against kiwiclient (github.com/jks-prv/kiwiclient).
- That the public KiwiSDR directory publishes a per-station SNR (used to rank Stand-ins).
- That the user's custom Mac Lyra matches upstream on everything checked here. Upstream facts: the TCI server (`src/tci_server.cpp`) handles `vfo`, `modulation`, `rx_filter_band`, `trx` and `audio_start`; transmit audio only flows into Lyra over TCI; the recorder default is `~/Lyra/Recordings` (`src/recorder/RecorderEngine.cpp`).
