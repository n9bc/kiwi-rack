# Nice Rack

![The Nice Rack window with six radios](site/img/rack-2400.jpg)

Nice Rack is a companion app for checking how your transmitted audio sounds far away. It runs six receivers at once, each on a different public [KiwiSDR](http://kiwisdr.com/), and all six follow your own radio's frequency over TCI. When you key up, it records how each distant KiwiSDR heard you and keeps the recordings from the ones that heard you clearly.

It runs beside your SDR program (Lyra first; any program with a TCI server) on the same computer, on Linux (CachyOS and other Arch-based systems) and Windows. Receive audio is demodulated on your machine by WDSP, so every remote station sounds like your own radio.

## Status

The engine is in [`engine/`](engine/README.md) and the window, with all six faceplates, is in [`frontend/`](frontend/).

- [`site/`](site/) is the website: a landing page with pictures of each radio, the documentation and a short how-to. Open `site/index.html` in a browser, or publish it with GitHub Pages (Settings > Pages > Source: GitHub Actions; the `Website` workflow does the rest).
- [`docs/linux.md`](docs/linux.md) installs and runs Nice Rack on CachyOS and other Arch-based Linux.
- [`docs/windows.md`](docs/windows.md) installs and runs Nice Rack on Windows 10 and 11.
- [`HANDOFF.md`](HANDOFF.md) is the build brief for version 1.
- [`CONTEXT.md`](CONTEXT.md) is the glossary. Use its terms exactly.
- [`docs/adr/`](docs/adr/) holds the decisions and the reasons for them.

## Station etiquette

Nice Rack identifies itself to every station as `N9BC`. It holds at most one channel on any one KiwiSDR, skips stations that need a password, and never reconnects to a station that has timed it out.

## Licence

GPL-3.0-or-later. See [`LICENSE`](LICENSE).
