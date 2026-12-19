# Nice Rack user guide

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk. Things in this guide may change between versions.

- [What Nice Rack is](#what-nice-rack-is)
- [Your callsign](#your-callsign)
- [The window](#the-window)
- [Using the rack](#using-the-rack)
- [AUDITION](#audition)
- [Recordings and the Hearing test](#recordings-and-the-hearing-test)
- [Settings file](#settings-file)
- [Command-line options](#command-line-options)
- [Try it without a radio](#try-it-without-a-radio)
- [Station etiquette](#station-etiquette)
- [Troubleshooting](#troubleshooting)
- [Known limits](#known-limits)

## What Nice Rack is

![How Nice Rack works](../site/img/how-it-works.svg)

Nice Rack is two programs that install together:

- **`nicerack`**, the window: the six radio faces in the rack, RECORD, AUDITION, RX, the ⚙ settings gear (with Mute on TX), the Help menu and the station picker.
- **`kiwi-rack-engine`**, the engine: it holds the Kiwi connections, follows your radio over TCI, demodulates each Kiwi with WDSP and records each Over.

You only start the window. If no engine is running, the window starts one and stops it again when you close the window. Closing the window also saves any Over that is being recorded. The two talk over `ws://127.0.0.1:40110`, on your own computer only.

Nice Rack is a TCI **client**. It listens to your SDR program and never keys it, tunes it or changes its settings. Other TCI programs such as WSJT-X or a logger keep connecting to your SDR program as before.

## Your callsign

Every KiwiSDR shows its owner the name each listener connects with. Nice Rack uses the `clientName` in the [settings file](#settings-file), and it starts out as `KA0XYZ`, a placeholder that Nice Rack writes into the file the first time it runs. Set it to your own before you connect to any Kiwi:

```json
"clientName": "W1AW"
```

The quickest way to the file is the **⚙** gear, then **Open settings folder (rack.json)**. Close Nice Rack before you edit the file, then start it again. Until you change it, the engine log warns that the callsign is still `KA0XYZ`.

## The window

![The top bar: Help menu, RECORD, AUDITION, RX, your frequency and mode, the two status lights and the settings gear](../site/img/guide-top.png)

![Above every radio: station name, PINNED or AUTO, radio picker, SOLO, signal and volume](../site/img/guide-station.png)

| Control | What it does |
|---|---|
| **RECORD** | Dim when off. A red ring when armed: every Over you transmit is recorded. Solid red and pulsing while an Over is being recorded. |
| **AUDITION** | Tries up to 50 Kiwis on your current frequency and fills the radios set to Auto with the best. It shows its progress while it runs. The menu under it picks United States, Australia or Worldwide. |
| **RX** | Mutes and unmutes what you hear. |
| **⚙** (top right) | Settings: **Mute on TX** (silences the rack while you transmit; recording carries on), **Open settings folder** (where `rack.json` lives, for your callsign), Mouse and keys, and About. |
| **Help** (menu bar) | User guide (**F1**), How-to, Mouse and keys, Report a problem, and About Nice Rack. |
| Frequency and mode | Your radio's frequency and mode, as it reports them over TCI. |
| Radio connected, Engine running | Green when the engine has your radio over TCI, and when the window has the engine. |
| Station name above each face | Click it to open the station picker. **PINNED** means you chose the station; **AUTO** means AUDITION may change it. **SOLO** marks the radio you hear. The signal in dBm and the radio's volume are on the right. |
| Radio name beside it (990 ▾) | Linux and Windows. Click it to choose which radio hangs in that slot: 7760, 990, 7851, 9000D, HL2 Robyn or HL2-DUO. Any radio can go in any slot, and the same radio can fill several slots. The station stays with the slot; only the face changes. Nice Rack remembers your choice. |

## Using the rack

![One radio, the HL2-DUO, zoomed in: station name, radio picker, display, E1 volume knob, POWER key and tuning knob](../site/img/guide-face.png)

- Click anywhere on a radio that isn't a working control to select it: it becomes the **Solo** radio, the one you hear, outlined in cyan. Clicking it again leaves it selected.
- The **RX** switch in the top bar mutes and unmutes what you hear. It's remembered for next time.
- The **⚙** gear in the top-right corner holds **Mute on TX**, a shortcut to the folder with your settings file, and About Nice Rack.
- Double-click a radio to zoom in on it. It fills the window and becomes the Solo radio, so you keep hearing it while the others stay silent. Double-click it again, or press **Esc**, to see the whole rack; it stays the Solo radio.
- The **Help** menu opens this guide (**F1**), the how-to, a summary of the mouse and keys, a link for reporting a problem, and About Nice Rack with the version, licence and credits.

![The Help menu, the settings gear menu with Mute on TX, and the radio picker open above a radio](../site/img/guide-menus.png)

![The Mouse and keys window from the Help menu](../site/img/screen-keys.png)

![About Nice Rack, with the version, licence and credits](../site/img/screen-about.png)
- The knobs, keys and soft keys that mean something on a KiwiSDR work: power, volume, mute, RF gain, record, and the screen and display keys. Drag a knob or use the scroll wheel over it. Hold a key for its second job. Many other controls are drawn but don't do anything yet.
- The big main tuning knob on every face tunes your own radio: drag it or use the scroll wheel over it (10 Hz a step when dragged, 50 Hz a notch of the wheel). Your radio retunes, and the top bar and all six Kiwis follow it as they do when you turn the radio's own knob. The dial shows LOCK and won't move while you transmit or while your radio isn't connected.
- Band, mode and filter follow your radio, so those controls on the faces only select the radio.
- Every move of your VFO retunes all six Kiwis. During an Over the frequency is held, and in split the Kiwis follow your transmit VFO while you transmit.
- Nice Rack works in **USB, LSB, CW and AM**. In any other mode (DIGU, FM and so on) the radios stay where they were and show "mode not supported".
- AGC is fixed at medium on every radio, so they compare fairly.
- A radio whose Kiwi can't receive your frequency sits idle and is left out of the Hearing test.
- Powering a radio off with its power key releases its Kiwi channel at once.

## AUDITION

AUDITION answers "which Kiwis hear this frequency best right now?"

1. It takes up to 50 candidates from the public KiwiSDR directory, in the region you picked, skipping any that need a password, that are full, that have timed you out, or that sit behind the kiwisdr.com shared proxy.
2. It listens to them about 8 at a time for about 3.5 seconds each, measuring the signal on your frequency inside your filter width.
3. It ranks them, and fills every radio set to **Auto** with the best ones, so no two radios share a Kiwi. **Pinned** radios keep their stations.

A full run takes about 25 seconds. If you key up during a run, it keeps the scores it has and finishes after you unkey. It works best with a signal on the frequency: your own Over, a beacon, a net or FT8. On a dead frequency it can only rank by noise.

Set `homeGrid` and `auditionRadiusMiles` in the settings file to keep it to Kiwis within a set distance of you.

## Recordings and the Hearing test

Each Over goes in its own folder, named for the UTC time and the frequency, for example `2026-12-14_180512Z_7151.000kHz`. Inside is one 48 kHz WAV file per radio, named for its station, with a JSON info file beside each.

| | |
|---|---|
| Linux and macOS | `~/Lyra/Rack` |
| Windows | `C:\Users\<you>\Lyra\Rack` |

The folder sits beside Lyra's own `Recordings` folder, never inside it, so it doesn't count against Lyra's recording limit.

The **Hearing test** checks whether each Kiwi really heard you:

- Your signal must be at least 15 dB above the band as it was just before you keyed up (adjust with `hearingThresholdDb`).
- It must follow your keying: there while you transmit and gone within about a second of unkeying. A station that's still there after you unkey is someone else, and doesn't count.
- Each Kiwi's delay is measured from its GPS timestamps where it sends them, and from the signal itself where it doesn't.

Recordings that fail go into `Not heard`, which is emptied after 24 hours. Noise reduction and notch are switched off while recording, so the files are what the Kiwi heard. The info file says why a Kiwi did or didn't count, and flags anything doubtful, such as clipping or a busy noise window.

## Settings file

The first time, Nice Rack writes its settings with six radios set to Auto and no stations yet.

| | |
|---|---|
| Linux | `~/.config/nice-rack/rack.json` |
| macOS | `~/Library/Preferences/nice-rack/rack.json` |
| Windows | `%LOCALAPPDATA%\nice-rack\rack.json` |

Most of it is set from the window. These keys are worth knowing:

| Key | Meaning |
|---|---|
| `clientName` | The name every Kiwi owner sees. **Set it to your callsign.** Default `"KA0XYZ"`; an empty value also means `"KA0XYZ"`. |
| `homeGrid` | Your Maidenhead grid square, such as `"EN52"`. Shows distances in the station picker. |
| `tci` | Where your SDR program's TCI server is. Default `"ws://127.0.0.1:40001"`. |
| `recordingsRoot` | Where recordings go. Default `"~/Lyra/Rack"`. |
| `auditionRegion` | `"us"`, `"au"` or `"world"`: where AUDITION looks for Kiwis. Default `"us"`. |
| `auditionRadiusMiles` | Only audition Kiwis within this many miles of `homeGrid`. `0` means no limit. |
| `hearingThresholdDb` | How far above the band your signal must be to count as heard. Default `15`. |
| `assumedDelaySeconds` | The Kiwi delay used when a station doesn't send GPS time and none can be measured. Default `1.5`. |

Close Nice Rack before editing the file by hand. Keys it doesn't know are kept.

## Command-line options

| | |
|---|---|
| `nicerack --engine ws://host:port` | Connect to an engine somewhere else. Default `ws://127.0.0.1:40110`. |
| `nicerack --no-engine` | Never start an engine of its own. |

On Windows the engine that the window starts writes its messages to `%LOCALAPPDATA%\nice-rack\engine.log`.

## Try it without a radio

Nice Rack comes with six fake Kiwis and a fake radio, so you can try the whole window anywhere.

Linux and macOS, from a build folder:

```sh
build/bin/kiwi-rack-demo-radios /tmp/demo/rack.json &
build/bin/kiwi-rack-engine --config /tmp/demo/rack.json &
build/bin/nicerack --no-engine
```

Windows, in a Command Prompt in the Nice Rack folder:

```bat
start kiwi-rack-demo-radios.exe %TEMP%\demo\rack.json
start kiwi-rack-engine.exe --config %TEMP%\demo\rack.json
nicerack.exe --no-engine
```

## Station etiquette

KiwiSDRs are run by volunteers, so Nice Rack is polite with them:

- It shows your `clientName` to every station.
- It holds at most one channel on any one KiwiSDR.
- It skips stations that need a password.
- It never reconnects to a station that has timed it out. A full or dropped station is tried again after 1 minute, then 2, 4 and so on up to 15 minutes.
- Every powered-on radio holds its channel while the rack is open, so it's ready when you key up. Power off the radios you aren't using, and close Nice Rack when you're done.

## Troubleshooting

| What you see | What to do |
|---|---|
| Radio connected stays off | Turn TCI on in your SDR program and check its port is 40001, or set `tci` in the settings file. |
| Engine running stays off | Another program may be using port 40110. On Windows, look in `engine.log`. |
| A radio stays dark | Its Kiwi may be full, offline or unable to receive your frequency. Pick another station, or press AUDITION. |
| The radios don't follow my VFO | Check the mode is USB, LSB, CW or AM. During an Over the frequency is held until you unkey. |
| AUDITION doesn't change anything | Only radios set to **Auto** change. Click a pinned radio's name and choose Auto. |
| Every recording lands in Not heard | The far Kiwis may not hear you on that band right now. Try AUDITION while you transmit, make longer Overs, or lower `hearingThresholdDb`. |
| I hear stations that aren't my radio | That's the Solo radio's Kiwi. Switch **RX** off in the top bar to hear nothing. |
| Windows says it protected your PC | Click **More info**, then **Run anyway**. The installer isn't signed yet. |

Still stuck? [Open an issue](https://github.com/n9bc/kiwi-rack/issues) with your operating system, your SDR program and what you saw.

## Known limits

- Many faceplate controls are drawn but don't act on a Kiwi yet.
- No macOS package yet; build from source.
- The Windows installer isn't signed.
- The HL2-9000D's world clock pages aren't drawn; its DISP key steps past them.
- Playback inside the rack, and the CW skimmer windows on the 7760, 7851, 9000D and 990 faces, are planned but not built.
