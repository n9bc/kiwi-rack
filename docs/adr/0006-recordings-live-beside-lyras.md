# Recordings are saved beside Lyra's recordings folder, not inside it

Each Over is saved as WAV files in its own folder under `~/Lyra/Rack` (`%USERPROFILE%\Lyra\Rack` on Windows), a sibling of Lyra's recordings folder. Lyra's recorder counts every file under `Lyra/Recordings`, subfolders included, against a storage cap (5,120 MB by default, `src/recorder/RecorderEngine.cpp`) and refuses to record once it is reached, so Rack files inside it would eventually stop Lyra's own recorder. A sibling folder keeps all of the user's recordings together without counting against that cap.

The Over's folder is named `YYYY-MM-DD_HHMMSSZ_<freq>kHz`, for example `2026-12-14_153012Z_14230.000kHz`: seconds so two Overs in one minute do not collide, and no colons, which Windows rejects. Each file is named for its Remote Receiver: the name the user gave the Favorite, otherwise the Station's own name, with characters that are unsafe in file names removed. Beside each WAV is a JSON info file with the Remote Receiver's name and Kiwi address, Favorite or Stand-in, distance, tuning, gain, measured delay, noise, signal, SNR and the Hearing result with its flags.

There is no transmit-reference file in version 1. WAV is lossless, so judgments about transmit EQ are not colored by compression.

## Considered Options

- **A `Rack` subfolder of `Lyra/Recordings`.** Rejected because of Lyra's storage cap.
