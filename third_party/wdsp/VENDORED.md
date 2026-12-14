# Vendored WDSP

WDSP by Warren Pratt, NR0V, with the Linux and macOS port by John Melton, G0ORX/N6LYT.

- Source: https://github.com/g0orx/wdsp, commit 49084f5 (17 January 2022).
- Licence: GPL-2.0-or-later (see `COPYING`), which is compatible with Kiwi-Rack's GPL-3.0-or-later.
- Built as a static library by `CMakeLists.txt` in this folder. The upstream `Makefile` and the Java bindings are not used.
- Needs FFTW3 (double precision).

This port is older than WDSP 2.11, which Lyra bundles on Windows. The Windows build of Kiwi-Rack will need either this port with a Windows threading layer or TAPR's OpenHPSDR-wdsp source; that is a later task.

## Local changes

- FFT plans use `FFTW_ESTIMATE` instead of `FFTW_PATIENT` / `FFTW_MEASURE` (analyzer.c, bandpass.c, emph.c, firmin.c, fir.c, eq.c, siphon.c). Patient planning took 2 to 4 seconds per channel on the engine's main thread, which stalled every Kiwi connection and Audition while a Front End connected. Estimated plans are created at once; the filters are the same.
