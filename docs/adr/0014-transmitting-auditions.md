# Transmitting Auditions: Manual TX and TUNE, with hard limits on the radio

Audition (ADR 0012) compares Kiwis on whatever is already on the frequency. That works when a beacon, a net or the station being worked is there, and fails on a quiet frequency, where it can only rank by noise. The user wants to rank Kiwis by how they hear **their own** signal. Nice Rack now offers three ways to get a signal, chosen under AUDITION's **▾** or in Settings, and shown on the AUDITION key itself:

| Mode | Who transmits | What the key says |
|---|---|---|
| **Listen only** (default) | Nobody. Exactly ADR 0012. | `LISTEN ONLY` |
| **Manual TX** | The user keys and talks when told to. Nice Rack never keys the radio. | `TX: MANUAL` (amber) |
| **TUNE** | Nice Rack keys the SDR program's tune carrier over TCI (`tune:0,true;`). | `TX: TUNE` (red) |

Automatic Auditions (on a band change, or when a radio is set to Auto) always only listen. Only a press of AUDITION uses Manual TX or TUNE.

## Bursts

Manual TX and TUNE run in bursts, so no single transmission is long even when 50 Kiwis are compared:

1. A batch connects: up to 8 new Kiwis, plus the rack's own Auto Kiwis in the first batch. More than six Kiwis listen to every burst; most of them are background connections that never appear in a slot.
2. It listens for 2 seconds before anything is sent. In TUNE, if most Kiwis already hear more than 13 dB in the receive filter (plain noise scores about 7), the frequency is busy and nothing is transmitted.
3. The radio transmits for one burst (5 seconds by default, 2 to 10 in Settings) while every Kiwi in the batch measures it. Measuring carries on 1.5 seconds after unkey, to cover the Kiwis' delay.
4. The batch is released and the next one connects while the radio rests, for at least as long as it just transmitted.

50 Kiwis take about 7 bursts, about 35 seconds on the air.

## Limits that cannot be changed

- **10 seconds** per key-down. The Rack drops TUNE at the end of the burst, and a separate timer drops it at 10 seconds whatever else happens.
- **60 seconds** of transmitting in one Audition. A burst that would pass it is not started.
- **Rest** at least as long as the last burst, between bursts and before another transmitting Audition.
- **Low drive:** TUNE sets the SDR program's tune drive to 10% (1 to 25% in Settings) and puts the user's own tune drive back afterwards, when the program reported it.

## Stopping

TUNE stops and the carrier is dropped at once when the user clicks anywhere in the window, presses Esc, presses STOP, keys the radio themselves, or changes the mode; when the connection to the SDR program drops (TUNE off is sent again as soon as it is back); when the last window closes; when the radio does not report TUNE on within 3 seconds or off within 2; and when the engine quits. Manual TX stops on the same clicks and keys, and when the user has not keyed within 30 seconds of being asked.

## Making it obvious

- The AUDITION key shows the mode, in red for TUNE and amber for Manual TX.
- TUNE is refused until the user has confirmed it once, in a dialog that says Nice Rack will key the radio and lists these limits. The confirmation is saved (`tuneConfirmed`), and a rack.json that asks for TUNE without it is read as Listen only.
- While a transmitting Audition runs, it covers the window: what the radio is doing, a large countdown, Kiwis done, seconds transmitted of 60, and how to stop.
- After a TUNE Audition, a banner reminds the user to give their callsign.

## Scoring

Manual TX scores the same way as Listen only (ADR 0012), on the user's voice inside the receive filter. A tune carrier is one narrow line, which an average over the filter would bury, and some SDR programs put it on the dial frequency itself, outside an SSB filter. So TUNE scores the strongest bin within 3 kHz of the dial, minus the same measure taken in the 2 seconds before keying, so a spur that was already there cancels out.

## Considered options

- **One long carrier while all 50 Kiwis are tried.** Rejected: about 30 seconds of continuous carrier, too hard on radios and amplifiers.
- **Two-tone.** Rejected for now: TCI has no standard two-tone command, and a single carrier is easier for every Kiwi to measure the same way.
- **Transmitting on automatic Auditions.** Rejected: the radio must only key when the user has just asked it to.
