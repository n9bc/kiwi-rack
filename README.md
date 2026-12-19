<p align="center">
  <img src="site/img/banner.jpg" alt="Nice Rack: hear your own signal from six places at once" width="100%">
</p>

<p align="center">
  <a href="https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.2"><img alt="Newest release: 0.9.0-beta.2" src="https://img.shields.io/github/v/release/n9bc/kiwi-rack?include_prereleases&label=download&color=ffb547"></a>
  <img alt="Status: public beta" src="https://img.shields.io/badge/status-public%20beta-ffb547">
  <img alt="Platforms: Linux, Windows, macOS" src="https://img.shields.io/badge/platforms-Linux%20%7C%20Windows%20%7C%20macOS-4fd1c5">
  <img alt="Licence: GPL-3.0-or-later" src="https://img.shields.io/badge/licence-GPL--3.0--or--later-8b949e">
  <img alt="Radio link: TCI" src="https://img.shields.io/badge/radio%20link-TCI%20%7C%20Flex%20%7C%20Hamlib-4fd1c5">
</p>

> [!WARNING]
> **Nice Rack is beta software and a work in progress. Use it at your own risk.**
> **Not every button works yet.** More than half the faceplate controls (288 of 496 keys and knobs) work a Kiwi. The rest, such as the mode and transmit keys, are lamps that follow your own radio, are left to your radio, or aren't built yet, so pressing them does nothing.
>
> Features change from week to week, and it has been tested in one shack. It comes with no warranty of any kind (see [`LICENSE`](LICENSE), sections 15 and 16). You are the control operator of your own station: Nice Rack only listens to your radio and never keys it unless you turn on TUNE Audition yourself, but what you transmit while you use it is your responsibility.

# Nice Rack

**How do I sound?** Nice Rack answers that by letting you hear your own signal from six places at once.

It fills a rack with six receivers, each one a public [KiwiSDR](http://kiwisdr.com/) somewhere else in the country. All six follow your radio's frequency and mode over TCI, a FlexRadio's own network API, or Hamlib. Press **AUDITION** and it finds the six Kiwis that hear your frequency best. Press **RECORD**, key up, and it saves what each of them heard, keeping only the ones that really heard you.

It runs beside your SDR program (Lyra, ArcturusSDR, Thetis, ExpertSDR or anything else with a TCI server) on the same computer, or beside a FlexRadio, or any rig Hamlib's `rigctld` can drive (Icom, Yaesu, Kenwood, Elecraft…). The audio from every Kiwi is demodulated on your own machine by WDSP, so all six sound like your own receiver.

## See it work

[![Watch the 56-second demo: N9BC sends CW on 40 m and Nice Rack finds the Kiwis that hear it](site/img/demo-poster.jpg)](https://n9bc.github.io/kiwi-rack/#demo)

*56 seconds, sound on. Lyra and a Hermes Lite 2 send a CW test on 7.060.5 MHz. AUDITION finds the Kiwis that hear it, the strongest goes on the HL2-990, a narrower filter lifts it from 33 dB to 58 dB over the noise, and the video ends on the full rack. [Watch it on the website](https://n9bc.github.io/kiwi-rack/#demo) or [download the MP4](https://raw.githubusercontent.com/n9bc/kiwi-rack/main/site/img/demo-40m-cw.mp4) (5 MB).*

| Your radio sends | AUDITION picks the best six | One Kiwi in the spotlight |
|---|---|---|
| [![Lyra on 7.060.5 MHz CW](site/img/demo-lyra.jpg)](site/img/demo-lyra.jpg) | [![The rack during AUDITION](site/img/demo-audition.jpg)](site/img/demo-audition.jpg) | [![The HL2-990 face, soloed on a Massachusetts Kiwi](site/img/demo-spotlight.jpg)](site/img/demo-spotlight.jpg) |

## How it works

![Your radio sends its frequency and keying to the Nice Rack engine over TCI. Your signal goes out on the air to six public KiwiSDRs, which stream I/Q back to the engine. The engine demodulates it with WDSP, shows it in six faceplates and records each Over.](site/img/how-it-works.svg)

## What it does

| | |
|---|---|
| **Six receivers, one frequency** | Every radio in the rack is a real KiwiSDR on the internet. Tune your own radio, or turn the big tuning knob on any face, and all six retune with it, in USB, LSB, CW, AM or data (DIGU and DIGL). |
| **AUDITION** | One press tries up to 50 Kiwis on your frequency, about 8 at a time for 3.5 seconds each, ranks them by what they actually hear, and puts the best in every radio set to Auto. About 25 seconds for 50 stations. United States by default, Australia or worldwide on request. |
| **RECORD every Over** | Arm RECORD and every transmission is saved from all six at once: one folder per Over, one 48 kHz WAV per Kiwi, and an info file beside each. |
| **The Hearing test** | Your signal must be 15 dB over the band and follow your keying (there while you talk, gone when you unkey), so a stranger on the frequency doesn't count. Recordings that fail go to `Not heard`, which empties itself after a day. |
| **Sound made on your computer** | Each Kiwi sends raw I/Q, and WDSP demodulates it locally with the same AGC on all six, so the comparison is fair. |
| **Solo, zoom and Mute on TX** | Click a radio to make it the one you hear, or double-click it to fill the window. Mute on TX, in the ⚙ gear menu, silences the rack while you talk; the recording carries on. |
| **Pick your faceplates** | Click the model name above any radio to hang a different faceplate in that slot. |
| **Faceplates that work** | The keys and knobs that mean something on a Kiwi work, each radio on its own: noise reduction and blanker, notch, APF, listening width and PBT, AGC, squelch, RIT, REPLAY of the last 30 seconds, the scope keys and RACK 1-3 memories. They change only what you hear, never your recordings. |
| **Help built in** | A Welcome window for your callsign, and a Settings window, so there's no file to edit. The Help menu has a setup checklist that turns green as you go, the walkthrough of every screen, the user guide (F1), the how-to, Mouse and keys, and About. |
| **Polite to Kiwi owners** | One channel per Kiwi at most, no password-protected stations, and never a reconnect to a station that timed you out. |

## The six radios

Each Kiwi gets its own faceplate. The knobs and keys that mean something on a KiwiSDR work and say what they do: 288 of the 496 on the six faces, from power, volume and RF gain to the noise keys, the listening width, RIT and the scope. A key that would mean nothing on a Kiwi is relabelled (MOX is ON AIR, GEN 1-3 are RACK 1-3) or left blank. The [user guide](docs/user-guide.md#the-faceplate-keys-and-knobs) lists every one. The Hermanati seal is on the tuning knobs and the Six Ears mark is on the rack ears.

| | |
|---|---|
| [![HL2-7760](site/img/hl2-7760.jpg)](site/img/hl2-7760.jpg)<br>**HL2-7760**: two receivers' worth of meters over a wide spectrum scope. | [![HL2-990](site/img/hl2-990.jpg)](site/img/hl2-990.jpg)<br>**HL2-990**: a large touch-style screen with bandscope, waterfall and a sub-receiver display. |
| [![HL2-7851](site/img/hl2-7851.jpg)](site/img/hl2-7851.jpg)<br>**HL2-7851**: a wide centre screen between two columns of paired knobs. | [![HL2-9000D](site/img/hl2-9000d.jpg)](site/img/hl2-9000d.jpg)<br>**HL2-9000D**: two analogue meters, a fluorescent readout and a scope across the top. |
| [![HL2 Robyn](site/img/hl2-robyn.jpg)](site/img/hl2-robyn.jpg)<br>**HL2 Robyn**: a walnut front with a bar meter and a red LED readout. | [![HL2-DUO](site/img/hl2-duo.jpg)](site/img/hl2-duo.jpg)<br>**HL2-DUO**: a compact direct-sampling front with a backlit LCD and a big knurled knob. |

The whole rack, full size: [`site/img/rack.jpg`](site/img/rack.jpg).

### The window, explained

![The top bar](site/img/guide-top.png)

![Above every radio](site/img/guide-station.png)

![One radio, zoomed in](site/img/guide-face.png)

![The Help menu, the settings gear and the radio picker](site/img/guide-menus.png)

Every other window, from the Welcome window to the station picker and Settings, is in the [walkthrough](docs/walkthrough.md#every-screen).

## Get started

1. **Install Nice Rack** from the newest release, [0.9.0-beta.2](https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.2), or any release on the [Releases page](../../releases). Each one is listed in [CHANGELOG.md](CHANGELOG.md).
   - **CachyOS and other Arch-based Linux:** download `nice-rack-….pkg.tar.zst` and run `sudo pacman -U nice-rack-*.pkg.tar.zst`, or build the package yourself. Full steps: [docs/linux.md](docs/linux.md).
   - **Windows 10 and 11:** download `NiceRack-…-setup.exe` and run it. Full steps: [docs/windows.md](docs/windows.md).
   - **macOS (Apple silicon):** download `NiceRack-…-macos-arm64.zip`, unzip it, and drag **NiceRack** to Applications. It isn't notarized by Apple yet: the first time you open it, macOS says it can't check it for malicious software. Click **Done**, then open **System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to NiceRack. Or in Terminal, run `xattr -dr com.apple.quarantine` followed by the app's path (such as `/Applications/NiceRack.app`). Right-click **Open** no longer gets past this on recent macOS. Or build it: [docs/building.md](docs/building.md).
2. **Put your own callsign in.** Nice Rack shows your callsign to every KiwiSDR owner, so the first time it starts it asks for it, and connects to no Kiwi until you set it: [more](docs/user-guide.md#your-callsign).
3. **Turn on TCI** in your SDR program (port 40001). With a FlexRadio or a Hamlib rig, pick it under **Your radio** in the Welcome window instead.
4. **Start Nice Rack**, press **AUDITION**, arm **RECORD** and make an Over. **Help > Set up Nice Rack** shows each step turning green.

Every step and every screen, with pictures: [docs/walkthrough.md](docs/walkthrough.md). Your first Overs in ten minutes: [docs/howto.md](docs/howto.md).

## Documentation

| | |
|---|---|
| [Walkthrough: set up, then every screen](docs/walkthrough.md) | Install, TCI and the Welcome window step by step, then a picture of every window and menu with what each part does. |
| [How-to: your first Overs](docs/howto.md) | From a fresh install to six recordings of your own signal. |
| [User guide](docs/user-guide.md) | Every control, recordings, the settings file, AUDITION, the Hearing test and troubleshooting. |
| [Install on Linux](docs/linux.md) | CachyOS and other Arch-based systems. |
| [Install on Windows](docs/windows.md) | The installer, the zip and SmartScreen. |
| [Build it yourself](docs/building.md) | Linux, Windows (MSYS2) and macOS, plus the demo radios. |
| [Website](https://n9bc.github.io/kiwi-rack/) | The landing page, how-to and docs, built from [`site/`](site/). |
| [Glossary](CONTEXT.md) and [decisions](docs/adr/) | The words the code uses and why it works the way it does. |
| [Engine](engine/README.md) and [Front End protocol](docs/front-end-protocol.md) | For developers. |
| [Contributing](CONTRIBUTING.md) | How to suggest a feature or send a change. |

## Beta status

What works today, and what doesn't yet:

| | |
|---|---|
| Works | Following your radio over TCI, tuning it from any face's main dial, six live Kiwis, AUDITION and Area Audition, RECORD, the Hearing test, Solo, zoom, Mute on TX, the station and radio pickers, the Settings window, all six faceplates with live spectrum and waterfall. |
| Partly | Following a FlexRadio (SmartSDR API) or a rig through Hamlib's rigctld: built and tested against fake radios only, not yet on a real one. More than half the faceplate controls (288 of 496) act on a Kiwi; the rest are drawn but do nothing yet. Windows live screens have had little testing on real PCs. |
| Not yet | A signed Windows installer, the HL2-9000D's world clock pages, playback inside the rack, the CW skimmer windows. |

Found a bug? [Open an issue](../../issues/new/choose) with your operating system, your SDR program, and what you saw. Want to add something? See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

Nice Rack stands on the work of many hams and developers. Full details and licences are in [`NOTICE.md`](NOTICE.md).

| | |
|---|---|
| **[WDSP](https://github.com/g0orx/wdsp)** | The receive DSP inside Nice Rack, by Warren Pratt, NR0V, with the Linux and macOS port by John Melton, G0ORX/N6LYT, and contributions by David McQuate, WA8YWQ, and Jae Stutzman, K5JAE. Included in `third_party/wdsp/` under GPL-2.0-or-later. |
| **[Qt 6](https://www.qt.io)** | The window, the 3D faceplates, audio and networking. The Qt Company and contributors, LGPL-3.0 / GPL-3.0. |
| **[FFTW 3](https://www.fftw.org)** | The FFTs behind every spectrum and filter, by Matteo Frigo and Steven G. Johnson, MIT. GPL-2.0-or-later. |
| **[KiwiSDR](http://kiwisdr.com)** | The receivers themselves, by John Seamons, ZL4VO/KF6VO, and the protocol of its reference client [kiwiclient](https://github.com/jks-prv/kiwiclient). And thanks to every KiwiSDR owner who shares a receiver. |
| **TCI** | The open Transceiver Control Interface by [Expert Electronics](https://eesdr.com), which Nice Rack uses to follow your radio. |
| **[Lyra-SDR](https://github.com/N8SDR1/Lyra-SDR-cpp)** | The SDR program by Rick Langford, N8SDR, that Nice Rack was first built to run beside. |
| **[Hermes Lite 2](http://www.hermeslite.com)** | The radio in the demo, by Steve Haynal, KF7O, and the Hermes Lite community. |
| **Fonts** | [Inter](https://rsms.me/inter/) by Rasmus Andersson and [JetBrains Mono](https://www.jetbrains.com/lp/mono/), SIL Open Font License. |

## Licence

Copyright (C) 2026 Brent, N9BC.

Nice Rack is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It is distributed in the hope that it will be useful, but **without any warranty**; without even the implied warranty of merchantability or fitness for a particular purpose. See [`LICENSE`](LICENSE) for the full text and [`NOTICE.md`](NOTICE.md) for the third-party code it includes, such as WDSP.

KiwiSDR is a trademark of its owners. Nice Rack is not affiliated with KiwiSDR, Expert Electronics, Lyra, Apache Labs, Hermes Lite or any radio maker. The faceplates are original artwork in the style of classic radios; Icom, Yaesu and Kenwood and their model names are trademarks of their owners.
