# Record all six, then keep only Hearing Receivers

During an Over, every Front End records from key-up. When the Over ends, each Recording is tested: Hearing Receivers' files stay in the Over's folder, and the rest move to its `Not heard` subfolder, where they are deleted after 24 hours. Remote audio arrives one to two seconds late, so waiting to see who hears the signal before starting to record would cut off the start of every Recording. Files are moved rather than deleted at once because the test will sometimes be wrong (speech pauses, QRM in the noise window), and a deleted file cannot be recovered.

## How the test is measured

- On the Kiwi's I/Q before AGC, inside the Home Radio's filter width, after the local shift. Audio after AGC would compress the difference between signal and noise.
- Noise: the median power over the 2 seconds before key-up, from a rolling pre-roll buffer.
- Signal: the 90th percentile of 100 ms frames during the Over, offset by that Kiwi's measured delay, so pauses in speech do not pull it down.
- Hearing: signal at least 15 dB over noise by default, adjustable.
- The info file flags "noise unreliable" when QRM or a previous Over's tail falls in the noise window, and "clipping" when the Kiwi clipped on the signal.

## Considered Options

- **Delete non-hearing Recordings at once.** Rejected: a wrong test result would lose a good Recording for good.
- **Use the Kiwi's own per-packet RSSI.** Rejected: it covers the whole Kiwi passband, not the Home Radio's filter width.

## Following the keying (added after the first live tests)

Energy above the noise cannot tell the user's signal from another station that happens to be on the frequency, and during a two-tone test other SSB stations were being counted as Heard. A Heard Receiver must now also follow the keying:

- **On:** at least 30 % of the Over's 100 ms frames are within 3 dB of the threshold. A short burst from someone else does not count.
- **Off:** in the window 0.25 to 0.85 s after unkey (shifted by the Kiwi's delay), the signal is back within half the threshold of the noise. A station still there after unkey is someone else.
- **Busy frequency:** when the noise window was unreliable and there is nothing after unkey to check, the Receiver is not counted as Heard.

The Rack waits long enough after unkey for every Kiwi's check, but each Recording still ends at unkey plus the fixed tail. The info file records `notHeardBecause`, `onFraction` and the after-unkey level.

## Kiwis without GPS timestamps

Most Kiwis send no GPS timestamps, so their delay is unknown (measured ones are 0.1 to 0.25 s). A single guess (it was 1.5 s) put the start of the user's own signal into the noise window and made real signals look like noise. Now, for an unknown delay, the noise window ends 0.1 s after key-up (nothing of the user's can arrive earlier), and the Over is found by trying delays from 0.1 to 2 s in 0.1 s steps: the right one puts the signal inside the Over-length window and quiet just before and just after it. The after-unkey check follows the delay found, so a station that talks straight through is still caught.
