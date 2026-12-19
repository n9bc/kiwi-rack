# Nice Rack engine

The engine does the Rack's work with no Front End attached: it follows the SDR program over TCI, holds a Kiwi connection for each Favorite, demodulates each Kiwi's I/Q with WDSP, and records every Over while Armed (milestone 1 in the plan review).

## What works

- **Kiwi connections** (`src/kiwi/`): uncompressed I/Q with the Kiwi's AGC off at manual gain. The client name is the user's callsign (`clientName` in rack.json, `KA0XYZ` until set), and keepalives go out once a second. Time-outs, kicks, full stations and password stations are each recognised. A station that timed the user out is never reconnected; a full or dropped Favorite is tried again after 1 minute, then 2, 4 and so on up to 15 minutes, because each try briefly takes a channel.
- **Master VFO** (`src/rack/MasterVfo.cpp`):
    - Follows `vfo`, `dds`, `modulation`, `rx_filter_band`, `trx`, `tune` and `split_enable`.
    - Supports USB, LSB, CW and AM only. CW is centred on `dds`, with the sideband taken from the filter.
    - A key-up caused by TUNE is not an Over. The VFO is held during an Over, and in split the Kiwis follow VFO B while keyed.
- **Tuning** (`src/rack/FrontEnd.cpp`): every VFO move retunes each Kiwi, so its real frequency always matches the radio.
- **Local DSP** (`src/dsp/Demodulator.cpp`): one WDSP receive channel per Front End, with AGC fixed at medium. Noise reduction and notch are off while recording and restored afterwards.
- **Hearing test** (`src/hearing/HearingMeter.cpp`): measured as ADR 0005 describes. The Kiwi's delay is measured from its GPS timestamps when the station sends them; otherwise `assumedDelaySeconds` is used.
- **Recordings** (`src/record/`):
    - 48 kHz float WAV files in `~/Lyra/Rack/<YYYY-MM-DD_HHMMSSZ_freq>kHz/`, named for the Favorite, each with a JSON info file beside it.
    - Recordings that fail the Hearing test go to `Not heard/`, which is deleted after 24 hours.

## Not yet

These are listed in order of need:

- **Stand-ins** (ADR 0009) and the KiwiSDR directory.
- **Live audio**: Solo, Split Listening and the TCI receive audio.
- **The local connection** for Front Ends (ADR 0010).
- **Panafall data** from the Kiwi waterfall stream.
- **Sample-rate drift correction**: WDSP runs at the nominal 12 kHz.
- **DSP on its own threads.** WDSP is driven from the main thread today, and each channel takes 2 to 4 seconds to set up because WDSP plans its FFTs with `FFTW_PATIENT`. A saved FFTW wisdom file would remove most of that.
- **Mac and Windows builds.** Only Linux has been built so far. The vendored WDSP port targets Linux and macOS; Windows needs a threading layer or TAPR's source (see `third_party/wdsp/VENDORED.md`).

## Build and test

Needs CMake 3.21+, a C++20 compiler, Qt 6.4+ (Core, Network, WebSockets, Test) and FFTW3.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The tests run against a fake KiwiSDR and a fake TCI radio (`tests/fakes/`), so they need no network and no radio.

## Run

```sh
build/engine/kiwi-rack-engine --config rack.json --arm
```

`rack.json` is described in `src/rack/RackConfig.h`. In Lyra, turn TCI on first; it is off by default and listens on port 40001.
