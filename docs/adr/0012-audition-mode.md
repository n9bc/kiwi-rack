# Audition mode: try many Kiwis briefly, keep the best six

The user wants the six best receivers for the frequency they are on, out of many more than six. Holding 50 Kiwi Channels open at once would get that answer, but it would take a channel on 50 shared stations that other listeners need, use about 19 Mbit/s, and risk the user's callsign being blocked by Station operators. Audition mode gets the same answer by listening to each candidate briefly, a few at a time, and releasing it straight away.

## How an Audition runs

- **Candidates.** Up to 50 stations from the public directory (cached; ADR 0009), in the chosen region: the United States by default, or Australia, or worldwide. Stations are online, need no password, able to receive the Master VFO's frequency, not held by another Front End, and never one that has timed the user out. Skip any station with only one free channel left, so the Rack never takes a station's last seat.
- **A few at a time.** At most 8 candidates are connected at once, and never more than one channel on any Kiwi. Each gets about 3.5 seconds on the Master VFO: half a second to settle, then 3 seconds measured. It is then closed at once. A Kiwi that has not started sending within 6 seconds is skipped, and stations that cannot be scored are replaced by the next ones (at most 80 tried) until 50 are scored. Fifty candidates take about 30 seconds and use about 3 Mbit/s while it runs.
- **Score.** Each candidate is scored the same way as the Hearing test (ADR 0005): band power in the receive filter, 90th percentile, against the median noise in a quiet part of the same I/Q passband. Using one method means the Audition ranking agrees with the Hearing test later on. Stations that clip, or whose noise is unreliable, rank last.
- **Nothing to hear.** The score needs a signal on the frequency (the station being worked, a beacon, FT8). If no candidate scores more than 3 dB above its own noise, the Audition says "nothing on frequency to compare" and ranks by noise floor and directory SNR instead, and the user is told the result is weak.
- **Front Ends already connected** are measured in place, without reconnecting, so they compete on equal terms.

## Using the result

- **Auto and pinned Front Ends.** Each Front End is either pinned to its Favorite or set to Auto. Auditions fill only Auto Front Ends; a pinned Favorite is never replaced by an Audition. Front Ends without a Favorite are Auto.
- **Hysteresis.** An Auto Front End only moves to a new station when that station beats it by at least 3 dB (adjustable), so the Rack does not keep swapping between near equals.
- **Stand-ins** (ADR 0009) are taken from the latest Audition ranking first, when one exists for this band.
- **Never during an Over.** An Audition pauses while keyed and through the tail, and station changes wait until the Over has ended.

## When it runs

- When the user presses **Audition**.
- Automatically on a band change, at most once per 15 minutes per band (adjustable, can be switched off). Results are kept per band for 30 minutes.
- Never on ordinary VFO moves within a band.

## Etiquette

Every connection identifies with the user's callsign (`clientName`, sent as `ident_user`). Each candidate holds a channel for about 3.5 seconds, which counts for almost nothing against a station's 24 hour per-IP limit. A station that refuses, is full, or times the user out is dropped from the list for the rest of the day.

## Considered options

- **Hold 50 connections open and keep the top six.** Rejected: unfair to other listeners, heavy on bandwidth, and likely to get the user's callsign blocked.
- **Rank by directory SNR alone.** Rejected as the main method: it is a whole-band figure taken at another time, not the user's frequency now. Kept as a fallback.
