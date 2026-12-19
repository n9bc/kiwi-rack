# Notices and credits

Nice Rack
Copyright (C) 2026 Brent, N9BC

Nice Rack is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. See [`LICENSE`](LICENSE).

Nice Rack is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. It is beta software and a work in progress: use it at your own risk.

If you copy, change or build on Nice Rack, keep this notice and the copyright lines at the top of each source file, and release your changes under the same licence.

## Code included in this repository

| Component | Where | Authors | Licence |
|---|---|---|---|
| [WDSP](https://github.com/g0orx/wdsp) | `third_party/wdsp/` | Warren Pratt, NR0V. Linux and macOS port by John Melton, G0ORX/N6LYT. Contributions by David McQuate, WA8YWQ (Kaiser window and Bessel function) and Jae Stutzman, K5JAE. Local changes for Nice Rack are listed in `third_party/wdsp/VENDORED.md`. | GPL-2.0-or-later, used here under GPL-3.0 (`third_party/wdsp/COPYING`) |

## Libraries Nice Rack is built with

These are installed separately on Linux and macOS. The Windows download bundles them beside `nicerack.exe`.

| Library | Authors | Licence |
|---|---|---|
| [Qt 6](https://www.qt.io) (Core, Network, WebSockets, Gui, Qml, Quick, Quick 3D, Quick Controls 2, Multimedia, Concurrent) | The Qt Company Ltd and other contributors | LGPL-3.0; Qt Quick 3D under GPL-3.0 |
| [FFTW 3](https://www.fftw.org) | Matteo Frigo and Steven G. Johnson, Massachusetts Institute of Technology | GPL-2.0-or-later |
| Windows only: the MinGW-w64 runtime and the libraries Qt uses (ICU, HarfBuzz, FreeType, libpng, zlib, zstd and others), from [MSYS2](https://www.msys2.org) | Their respective authors | Each under its own licence, all permitting redistribution |

## Tools used to build and package it

[CMake](https://cmake.org), [Ninja](https://ninja-build.org), [MSYS2](https://www.msys2.org) and [Inno Setup](https://jrsoftware.org/isinfo.php) (Jordan Russell and Martijn Laan) build and package Nice Rack. None of their code is part of it.

## Protocols, references and thanks

No code from these projects is included, but Nice Rack would not exist without them.

- **[KiwiSDR](http://kiwisdr.com)** by John Seamons, ZL4VO/KF6VO. Nice Rack talks to KiwiSDRs using the protocol of the KiwiSDR server and its reference client [kiwiclient](https://github.com/jks-prv/kiwiclient). Thank you to every KiwiSDR owner who shares a receiver with the world.
- **TCI** (Transceiver Control Interface) by [Expert Electronics](https://eesdr.com), the open protocol Nice Rack uses to follow your radio.
- **[Lyra-SDR](https://github.com/N8SDR1/Lyra-SDR-cpp)** by Rick Langford, N8SDR, the SDR program Nice Rack was first built to run beside. Its TCI server, recordings folder and look shaped many of Nice Rack's choices.
- **[Hermes Lite 2](http://www.hermeslite.com)** by Steve Haynal, KF7O, and the Hermes Lite community, the radio used in the demo.
- **Fonts:** the screens and website are drawn in [Inter](https://rsms.me/inter/) by Rasmus Andersson and [JetBrains Mono](https://www.jetbrains.com/lp/mono/) by JetBrains, both under the SIL Open Font License 1.1, when they're installed. They aren't bundled.

## Names and artwork

KiwiSDR is a trademark of its owners. Nice Rack is not affiliated with or endorsed by KiwiSDR, Expert Electronics, Lyra, ArcturusSDR, Apache Labs, the Hermes Lite project or any radio maker. The six faceplates are original artwork drawn in the style of classic radios; Icom, Yaesu and Kenwood and their model names are trademarks of their owners. The Six Ears mark and the Hermanati seal are part of Nice Rack.
