# Noise reduction and notch switch off while an Over is recorded; AGC is fixed at medium

While an Over is being recorded, every Front End temporarily turns off its noise reduction and notch, and restores the user's settings after the recording tail ends. Both reshape audio and would hide or fake the transmit EQ changes the Recording exists to judge.

AGC stays on, fixed at medium on all six Front Ends, so every Recording goes through the same processing and they compare fairly. (An earlier version said AGC follows the Home Radio through the Master VFO, but TCI does not send an AGC setting.) Filter width follows the Home Radio through the Master VFO.

## Listening settings (December 2026)

The faceplates now set each Front End's listening: noise reduction (NR, NR2), notch, the spectral noise blanker, the CW peaking filter, a narrower or shifted listening filter, AGC (fast, medium, slow, long), squelch and RIT. Listening and recording share one demodulator, so at key-up every Front End is put back to the Master VFO's filter, medium AGC and none of these, and its listening settings come back when the Recording ends. The Hearing test always measures the Master VFO's filter, whatever is heard. The Kiwi's own noise blanker is the exception: it is a Station-side Control, stays as set during an Over, and the info file records it (`kiwiNoiseBlanker`).
