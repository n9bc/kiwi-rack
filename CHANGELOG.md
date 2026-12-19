# Changelog

What changed in each release of Nice Rack. The newest is at the top.

Versions follow [Semantic Versioning](https://semver.org). Until 1.0.0 the program is a beta: settings and behaviour may still change between versions. A beta is numbered like `0.9.0-beta.2`, and each one is published as a pre-release on the [Releases page](https://github.com/n9bc/kiwi-rack/releases) with downloads for Linux, Windows and macOS.

## [Unreleased]

### Added

- **Tune your radio from the rack:** the main tuning knob on every face now tunes your own radio over TCI, and the top bar and all six Kiwis follow it. It is locked while you transmit and while the radio is disconnected.

## [0.9.0-beta.1] - 2026-12-19

The first public beta.

### Added

- **The rack:** six radio faces in Qt Quick 3D (HL2-7760, HL2-990, HL2-7851, HL2-9000D, HL2 Robyn and HL2-DUO), each live on its own public KiwiSDR, with the Hermanati seal on the tuning knobs and Six Ears on the rack ears.
- **Following your radio over TCI:** every Kiwi retunes as your own VFO moves, with retunes rate-limited while the knob spins.
- **Sound made on your computer:** each Kiwi's I/Q is demodulated with WDSP, so filter, AGC, noise reduction and notch work the same on every radio.
- **AUDITION:** tries up to 50 Kiwis on your frequency, about 8 at a time, ranks them by what they actually hear, and fills the radios set to Auto. United States by default, Australia or worldwide on request. Stop and Restart; keying up pauses it instead of throwing it away; timeouts, refusals and the last Audition are kept across restarts.
- **The station picker:** click the name above a radio to choose its Kiwi, or set it to Auto.
- **Choose the radio for each slot:** any of the six faces in any slot, the same one in several slots if you like.
- **Click and zoom:** click a radio to select the one you hear; double-click it to fill the window and hear it alone, and double-click or press Esc to go back.
- **Help menu** with Mouse and keys and About Nice Rack (which shows the version), an **RX** switch to mute what you hear, and a **⚙** gear menu for Mute on TX and the settings file.
- **Your callsign:** the name Kiwi owners see is set with `clientName` in the settings file, and starts out as the placeholder `KA0XYZ`.
- **RECORD and the Hearing test:** every powered-on radio records each Over, and only the recordings from stations that actually heard you are kept. The test follows your keying and finds an unknown delay from the signal itself.
- **Mute on TX** and a Solo radio for listening to one Kiwi at a time.
- **Downloads:** a package for CachyOS and other Arch-based Linux, an installer and a zip for Windows 10 and 11, and an app for Apple silicon Macs, all built and tested on GitHub.
- The website, user guide, how-to and notices for the software Nice Rack uses.
- `--version` on both programs.

### Fixed

- The radio faces' screens no longer freeze, which made it look as if the radios stopped retuning during AUDITION.

[Unreleased]: https://github.com/n9bc/kiwi-rack/compare/v0.9.0-beta.1...HEAD
[0.9.0-beta.1]: https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.1
