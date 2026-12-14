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
