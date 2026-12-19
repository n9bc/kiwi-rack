# Vendored WDSP

WDSP by Warren Pratt, NR0V, with the Linux and macOS port by John Melton, G0ORX/N6LYT.

- Source: https://github.com/g0orx/wdsp, commit 49084f5 (17 January 2022).
- Licence: GPL-2.0-or-later (see `COPYING`), which is compatible with Kiwi-Rack's GPL-3.0-or-later.
- Built as a static library by `CMakeLists.txt` in this folder. The upstream `Makefile` and the Java bindings are not used.
- Needs FFTW3 (double precision).

This port is older than WDSP 2.11, which Lyra bundles on Windows.

## Local changes

- FFT plans use `FFTW_ESTIMATE` instead of `FFTW_PATIENT` / `FFTW_MEASURE` (analyzer.c, bandpass.c, emph.c, firmin.c, fir.c, eq.c, siphon.c). Patient planning took 2 to 4 seconds per channel on the engine's main thread, which stalled every Kiwi connection and Audition while a Front End connected. Estimated plans are created at once; the filters are the same.

On Windows the library is built from WDSP's own Windows code path (critical sections, events, `_beginthread`, MMCSS through `avrt`), and `linux_port.c` is left out. To build that path with MinGW-w64 (MSYS2 UCRT64):

- `comm.h` includes `<windows.h>` in lower case, and on compilers other than MSVC defines `_int64` and makes `__forceinline` plain `inline`, so `mlog10` is still emitted out of line as MSVC does.
- `iobuffs.h` names its struct `_wdsp_iob`, because `_iob` is a macro in the MinGW C library.
- The channel thread's entry is `wdspmain` on Windows too (it was `main`, which a DLL may define but a program may not).
- `analyzer.c` writes the 64-bit constant `1i64` as `1LL`.
- `emnr.c` copies the NR2 tables from `calculus.c` on Windows too. Upstream's Windows path reads them from a `calculus` file in the working folder, which Nice Rack doesn't ship, so NR2 got empty tables and silenced the audio.
