# Changelog

What changed in each release of Nice Rack. The newest is at the top.

Versions follow [Semantic Versioning](https://semver.org). Until 1.0.0 the program is a beta: settings and behaviour may still change between versions. A beta is numbered like `0.9.0-beta.2`, and each one is published as a pre-release on the [Releases page](https://github.com/n9bc/kiwi-rack/releases) with downloads for Linux, Windows and macOS.

## [Unreleased]

## [0.9.0-beta.3] - 2026-12-27

A fix release. The ON AIR, TUNE and TX lamps now light red on every face while you transmit, and the rack no longer stays keyed if your radio's connection drops mid-transmission.

> [!IMPORTANT]
> **A work in progress: not every button works yet.** More than half the faceplate controls (288 of 496 keys and knobs) work a Kiwi. The rest, such as the mode and transmit keys, are lamps that follow your own radio, are left to your radio, or aren't built yet, so pressing them does nothing.
>
> **Tried on real hardware so far:** **Hamlib** (`rigctld`) with a Yaesu FT-450D: the rack follows its frequency and mode, and ON AIR follows its transmit. **TUNE Audition** and **FlexRadio** support have still only been tested against simulated radios. Try them with care, watch your radio the first time, and please [open an issue](https://github.com/n9bc/kiwi-rack/issues) with what you find. Listen only, the default, never transmits.
>
> **On a Mac**, the app isn't notarized by Apple. The first time you open it, macOS says it can't check it: click **Done**, then open **System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to NiceRack. Or run `xattr -dr com.apple.quarantine /Applications/NiceRack.app` in Terminal.

### Fixed

- The transmit lamps now light while your radio transmits. ON AIR, TUNE and TX glow red on all six faces (only the HL2-DUO lit at all before, and barely), and the transmit LED on the S-meter lights too. Found on an FT-450D through Hamlib, where the VFO showed TX but ON AIR stayed dark.
- If the radio's connection drops while you transmit, the Over now ends there and then. Before, RECORD kept saying "Recording" and the rack stayed keyed until the radio came back.

## [0.9.0-beta.2] - 2026-12-19

The second public beta. Nice Rack now follows FlexRadio and Hamlib radios as well as TCI, can compare Kiwis on your own transmitted signal, and has an Audio Check that tells you how you sound. You can type a frequency on the HL2-7851, HL2-990 and HL2-9000D keypads. Many more of the faceplate keys and knobs work a Kiwi and say what they do, any face's main dial tunes your radio, and a setup checklist and a walkthrough of every screen help you get started.

> [!IMPORTANT]
> **A work in progress: not every button works yet.** More than half the faceplate controls (288 of 496 keys and knobs) work a Kiwi. The rest, such as the mode and transmit keys, are lamps that follow your own radio, are left to your radio, or aren't built yet, so pressing them does nothing.
>
> **Not yet tried on real hardware:** **TUNE Audition** (Nice Rack keying a low-drive tune carrier on your radio), **FlexRadio** support and **Hamlib** (`rigctld`) support have only been tested against simulated radios so far. Try them with care, watch your radio the first time, and please [open an issue](https://github.com/n9bc/kiwi-rack/issues) with what you find. Listen only, the default, never transmits.
>
> **On a Mac**, the app isn't notarized by Apple. The first time you open it, macOS says it can't check it: click **Done**, then open **System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to NiceRack. Or run `xattr -dr com.apple.quarantine /Applications/NiceRack.app` in Terminal.

### Added

- **Type a frequency on the keypad:** on the HL2-7851, HL2-990 and HL2-9000D the band keys are a number keypad. Type kHz or MHz, press ENT, and your radio tunes there, with the same TX lock as the dial. The screen shows the digits as you type.
- **FlexRadio and Hamlib radios:** besides TCI programs, Nice Rack now follows a **FlexRadio** 6000/8000 directly over its own network API (it finds the radio by itself; SmartSDR can stay open, no SmartSDR CAT needed), and **most other rigs** (Icom, Yaesu, Kenwood, Elecraft…) through Hamlib's `rigctld`. Pick yours under **Your radio** in Settings or the Welcome window. Sync, the faces' main dials and Manual TX Audition work with all three; TUNE Audition works with TCI and Flex, not Hamlib (ADR 0015).
- **Transmitting Auditions:** AUDITION can now compare Kiwis on your own signal. Choose **Listen only** (the default, never transmits), **Manual TX** (a countdown tells you when to key and talk; Nice Rack never keys your radio) or **TUNE** (Nice Rack keys a low-drive tune carrier, after you confirm once). The AUDITION key shows the mode. Both transmitting modes run in short bursts with hard limits: 10 s per transmission, rest between bursts, 60 s per Audition, a busy-frequency check first, and an instant stop on a click, Esc, your own PTT or a lost radio connection.
- **Tune your radio from the rack:** the main tuning knob on every face now tunes your own radio over TCI, and the top bar, all six Kiwis and every face's dial follow it. It is locked while you transmit and while the radio is disconnected.
- **Noise keys on every radio:** NR, NR2, NB (the Kiwi's own noise blanker), SNB, NOTCH and APF, each radio set on its own. Auto-notch stays off in CW, where it would remove the signal.
- **Listening trim:** BW and FIL step a narrower listening width, the PBT knobs move the passband's edges, AGC steps fast, medium, slow and long, and the SQL knobs set squelch.
- **RIT** as a listening offset, with the RIT key, the RIT and clarifier knobs and CLEAR. The Kiwi isn't retuned, and the offset survives your tuning.
- **OVL and AUTO RF:** the old P.AMP key is an OVL lamp that lights when a Kiwi overloads, and A-LNA is AUTO RF, which lowers a Kiwi's gain when it clips, only between Overs. Recordings note a Kiwi overload.
- **Time left:** each radio shows how long its Kiwi allows you (⏳ 14 min), and TIME / WWV is now TIME LEFT.
- **REPLAY:** VOICE KEYER, VK and VK REC play the last 30 seconds you heard from that radio.
- **Area Audition:** a centre grid square, a radius, and "one ear per area" to keep the Auto radios apart. AUDITION has a **▾** menu for its region, area and Stop.
- **Settings window and first-run setup:** callsign, grid square, TCI address, Hearing threshold and Audition settings, from the ⚙ gear or a radio's MENU or SETTINGS key. No more editing rack.json.
- **Data modes:** DIGU and DIGL are followed and heard as USB and LSB.
- **Rack memories:** GEN 1-3 are RACK 1-3; hold to store all six stations, tap to recall them. ANT, RX ANT and INPUT open that radio's station picker.
- **Honest lamps:** MOX, TRANSMIT and SEND are now ON AIR and light while your radio transmits, TX and TUNE light too, and band, mode and split keys light for your radio's state. VOX, 2-TONE and PS are blank.
- **Audio Check: how do I sound?** One window gets you ready (radio connected, a mode Nice Rack hears, stations in the rack, Mute on TX, RECORD armed, each with a button), counts the seconds while you key up and talk, and then lists which Kiwis heard you and how well, in plain words, with a ▶ Play button that plays each Kiwi's Recording in the rack. You key the radio yourself: Nice Rack never keys it here.
- **Top-bar buttons** for **AUDIO CHECK**, **REPLAY** (the selected radio's last 30 seconds, or ■ STOP) and **SETTINGS**, so they're easy to find. The top bar squeezes to fit narrower windows.
- **The fake radio can key:** type `key` and `unkey` in `kiwi-rack-demo-radios` to make an Over without a radio.
- **Set up Nice Rack** in the Help menu: a checklist of the five setup steps (engine, callsign, radio over TCI, stations, RECORD) that turns green as each is done, with buttons for Settings, AUDITION and RECORD.
- **A walkthrough** ([docs/walkthrough.md](docs/walkthrough.md) and on the website): setting up step by step, then a picture of every window and menu with what each part does. **Help > Every screen** opens it.
- **An app icon:** a rack faceplate with the Six Ears mark, on Linux, Windows and macOS.
- **More of every face works** (166 of the 496 keys and knobs before this, 288 now): ZOOM / SPAN, dB SPAN / REF.LEV, AVG, PEAK HOLD and waterfall SPEED on the scope; AGC-T knobs, AGC OFF and AUTO AGC; a manual notch on MN / NCH with its NOTCH and width knobs; the NB level and APF gain knobs; Z-BEAT; STEP; BW LOCK; VISUALS and EXIT; DSP steps the noise reduction; a press on an AF knob mutes; the SUB AF knobs and MUTE B work the one Kiwi; and TOOLS is REC on the two faces with no REC key.

### Changed

- **Mouse and keys** is arranged by the rack, the top bar, a radio's knobs and keys, and the keyboard, and scrolls when the window is small. About Nice Rack links to this CHANGELOG.
- The README, user guide, how-to, install pages and website are brought up to date with all of the above, with new screenshots of every screen.
- **Ready to sign the Mac app:** releases sign it with a Developer ID and have Apple notarize it once the signing secrets are set up ([how](docs/maintaining.md#4-sign-and-notarize-the-mac-app)). Until then it stays unsigned, as before.
- MN, NCH and the faces' "manual notch" keys are a manual notch now, not a second automatic-notch key.
- Nice Rack connects to no Kiwi, and AUDITION doesn't run, until you set your own callsign: `KA0XYZ` has the form of a real callsign.
- Recordings and the Hearing test always use your radio's filter and medium AGC with no noise reduction, notch, squelch or RIT, whatever each radio is set to for listening (ADR 0007).

### Fixed

- Noise reduction and notch, which the docs promised, could never be switched on.
- Pinning or recalling a station that timed you out no longer reconnects to it, and pinning a radio to the station it already has no longer reconnects it.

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

[Unreleased]: https://github.com/n9bc/kiwi-rack/compare/v0.9.0-beta.3...HEAD
[0.9.0-beta.3]: https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.3
[0.9.0-beta.2]: https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.2
[0.9.0-beta.1]: https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.1
