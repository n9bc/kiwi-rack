# Nice Rack

Tune public KiwiSDR receivers from the user's own Front Ends, following the Home Radio over TCI, the FlexRadio API or Hamlib (ADR 0015), with the sound produced by WDSP on the user's machine, not by the station.

## Language

### Receivers

**Remote Receiver**:
A KiwiSDR on the internet that is tuned and listened to from a Front End. It can only receive.
_Avoid_: Web SDR, WebSDR (PA3FWM's separate system, out of scope), OpenWebRX (out of scope), node, station server

**Favorite**:
A Remote Receiver the user has assigned by hand to a Front End, optionally with a name of the user's choosing. No two Front Ends may share a Favorite.
_Avoid_: Preset, bookmark, pinned station

**Audition**:
A short trial of up to 50 Remote Receivers on the Master VFO's frequency, up to 8 at a time for about 3.5 seconds each, to rank them by measured signal. The best fill the Auto Front Ends (ADR 0012).
_Avoid_: scan, sweep

**Auto Front End**:
A Front End that takes its Remote Receiver from the latest Audition instead of being pinned to a Favorite.

**Stand-in**:
A Remote Receiver picked automatically from the public KiwiSDR directory to fill a Front End while its Favorite is full, offline or has timed the user out. It is the free receiver with the best signal within a set distance of the Favorite (300 miles by default; distances are always shown in miles). It is never a Remote Receiver another Front End holds, nor one that needs a password. It stays in place while its signal is good, and the Front End returns to the Favorite only when the Stand-in's signal degrades and the Favorite is free (thresholds in ADR 0009).
_Avoid_: Backup, fallback, substitute

**Station**:
The person or site that runs a Remote Receiver and sets its access rules (time limits, channel limits).
_Avoid_: Host, operator's server

**Client name**:
The name every connection shows to the Station: the user's callsign, `clientName` in rack.json. Until the user sets it (the placeholder is `KA0XYZ`), no Front End connects and no Audition runs.
_Avoid_: User name, login

**Out of coverage**:
A Front End whose Remote Receiver cannot receive the Master VFO's frequency. It sits idle, gets no Stand-in, and is left out of the Hearing test.
_Avoid_: Offline, unavailable

### Streams

**I/Q Stream**:
The narrow (about 12 kHz) raw complex-sample feed from a Remote Receiver that local DSP demodulates.
_Avoid_: Audio stream, IQ audio

**Waterfall Stream**:
The Remote Receiver's own spectrum feed, which can span 0–30 MHz and fills the console's panafall.
_Avoid_: Spectrum, FFT, panadapter feed

### Processing

**Local DSP**:
The receive-audio processing (demodulation, filters, AGC, noise reduction, notch, squelch, RIT) that runs on the listener's machine using WDSP. Each Front End is listened to with its own settings, set from its faceplate; while recording an Over every Front End uses the Master VFO's filter and medium AGC with nothing else (ADR 0007).
_Avoid_: Lyra audio, Lyra processing

**Station-side Control**:
A setting that changes the Remote Receiver itself, such as tuning, waterfall zoom or its noise blanker, as opposed to a Local DSP setting.
_Avoid_: Kiwi buttons, remote settings

### Console

**Front End**:
One of the user's own control surfaces (its look, buttons and displays), built separately from Lyra. Each Front End is a complete receiver with its own Remote Receiver connection and its own Local DSP.
_Avoid_: Skin, theme, Lyra layout

**Muted**:
A Front End whose audio the user has silenced with its own mute control. It keeps its Kiwi Channel, displays and Recordings. Separately, the Rack-wide Mute on TX toggle silences every Front End while transmitting, without stopping Recordings.
_Avoid_: Powered Off, silenced, solo-off

**Mute on TX**:
A Rack-wide toggle, off by default. When on, no Front End is heard while the Home Radio is transmitting (TCI `trx`); Recordings continue.
_Avoid_: TX mute, auto-mute

**Powered Off**:
A Front End the user has switched off in the Rack. It holds no Kiwi Channel, gets no Stand-in, and makes no Recordings until switched back on.
_Avoid_: Disabled, muted, removed

**Rack**:
The six Front Ends shown together and running at the same time, each possibly on a different Remote Receiver and band.
_Avoid_: Layout, dashboard

**Master VFO**:
The single frequency that every Front End in the Rack follows, so all six monitor the same signal on different Remote Receivers. It carries the Home Radio's frequency, mode (USB, LSB, CW or AM) and filter width. It does not change during an Over. Noise reduction and notch are not part of it: each Front End sets those for itself. While the SDR program is unavailable, the Rack keeps the last Master VFO and goes on receiving.
_Avoid_: Main VFO, sync frequency, VFO A

**Kiwi Channel**:
One of the limited listener slots on a Remote Receiver. Each powered-on Front End holds one for as long as the Rack is open.
_Avoid_: Slot, user, connection

### Listening

**Home Radio**:
The user's own radio as run by their SDR program (Lyra first; any program with a TCI server). It sets the Master VFO and is also an audio source the user can listen to.
_Avoid_: Local radio, my rig, HL2

**Solo**:
The default listening state: exactly one Front End is heard and the other five are silent while their displays keep running.
_Avoid_: Focus, active receiver, mute others

**Split Listening**:
An optional listening state with the Home Radio in one ear and one Front End in the other, for comparing home against remote.
_Avoid_: Stereo, binaural, diversity

### Recording

**Recording**:
A saved audio file of what a Front End heard during an Over, kept so the user can play it back and judge their own transmitted audio. It is made with noise reduction and notch off, so it holds the signal as the Station received it.
_Avoid_: Capture, clip, log

**Armed**:
The state in which the next Over will be recorded. The user arms it with the record button on any Front End (arming from Lyra is a later addition); nothing is recorded until they key up. It stays Armed across Overs until the user presses the button again.
_Avoid_: Recording mode, standby

**Over**:
One transmission, from key-up to unkey. A key-up caused by TUNE is not an Over. Each Over that happens while Armed produces one set of Recordings in its own folder. There is no recording of the user's own transmit audio.
_Avoid_: Transmission, TX session, take

**Playback**:
Choosing a saved Recording from a past Over and listening to it inside the Rack. One file plays by default; optionally a second file can be picked to play at the same time, one in each ear, the same way Split Listening works live.
_Avoid_: Replay, review

**Hearing Receiver**:
A Front End whose Remote Receiver picks up the user's transmitted signal at readable strength during an Over (15 dB above its noise level just before key-up by default, adjustable; measured as in ADR 0005). Every Front End records; only Hearing Receivers' Recordings are kept.
_Avoid_: Active receiver, good receiver

**Not heard**:
The subfolder of an Over's folder that holds the Recordings of Front Ends that were not Hearing Receivers. They are deleted after 24 hours.
_Avoid_: Rejected, discarded

**Audio Check**:
The use where the user transmits from the Home Radio and listens to how the Remote Receivers hear it, in order to tune their transmit audio.
_Avoid_: Signal report, TX test, sound check
