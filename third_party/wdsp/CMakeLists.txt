# WDSP by Warren Pratt, NR0V; Linux/macOS port by John Melton, G0ORX/N6LYT.
# Vendored from https://github.com/g0orx/wdsp at 49084f5 (GPL-2.0-or-later).
cmake_minimum_required(VERSION 3.21)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFTW3 REQUIRED IMPORTED_TARGET fftw3)
find_package(Threads REQUIRED)

set(WDSP_SOURCES
    amd.c ammod.c amsq.c analyzer.c anf.c anr.c bandpass.c calcc.c calculus.c
    cblock.c cfcomp.c cfir.c channel.c comm.c compress.c delay.c dexp.c div.c
    eer.c emnr.c emph.c eq.c fcurve.c fir.c firmin.c fmd.c fmmod.c fmsq.c gain.c
    gen.c icfir.c iir.c iobuffs.c iqc.c lmath.c main.c meter.c
    meterlog10.c nbp.c nob.c nobII.c osctrl.c patchpanel.c resample.c rmatch.c
    RXA.c sender.c shift.c siphon.c slew.c snb.c syncbuffs.c TXA.c utilities.c
    varsamp.c version.c wcpAGC.c wisdom.c)

# Windows builds take WDSP's own Windows path (critical sections, events, MMCSS); the others the port.
if(NOT WIN32)
    list(APPEND WDSP_SOURCES linux_port.c)
endif()

add_library(wdsp STATIC ${WDSP_SOURCES})
target_include_directories(wdsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(wdsp PUBLIC PkgConfig::FFTW3 Threads::Threads)
if(WIN32)
    target_link_libraries(wdsp PUBLIC avrt)
else()
    target_compile_definitions(wdsp PRIVATE _GNU_SOURCE)
    target_link_libraries(wdsp PUBLIC m)
endif()
if(MSVC)
    target_compile_options(wdsp PRIVATE /O2 /w)
else()
    target_compile_options(wdsp PRIVATE -O3 -w)
endif()
set_target_properties(wdsp PROPERTIES POSITION_INDEPENDENT_CODE ON C_STANDARD 99)
