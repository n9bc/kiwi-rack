# Nice Rack user guide

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk. **Not every button works yet:** More than half the faceplate controls (288 of 496 keys and knobs) work a Kiwi. The rest, such as the mode and transmit keys, are lamps that follow your own radio, are left to your radio, or aren't built yet, so pressing them does nothing. Things in this guide may change between versions.

New to Nice Rack? The [walkthrough](walkthrough.md) sets it up step by step and shows every screen with a picture. In the program, **Help > Set up Nice Rack** shows a checklist that turns green as you go, and **AUDIO CHECK** in the top bar walks you through your first Over and shows who heard you.

- [What Nice Rack is](#what-nice-rack-is)
- [Your callsign](#your-callsign)
- [The window](#the-window)
- [Using the rack](#using-the-rack)
- [The faceplate keys and knobs](#the-faceplate-keys-and-knobs)
- [AUDITION](#audition)
- [Audio Check: how do I sound?](#audio-check-how-do-i-sound)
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

- **`nicerack`**, the window: the six radio faces in the rack, RECORD, AUDITION, AUDIO CHECK, REPLAY, RX, SETTINGS, the ⚙ settings gear (with Mute on TX), the Help menu and the station picker.
- **`kiwi-rack-engine`**, the engine: it holds the Kiwi connections, follows your radio over TCI, demodulates each Kiwi with WDSP and records each Over.

You only start the window. If no engine is running, the window starts one and stops it again when you close the window. Closing the window also saves any Over that is being recorded. The two talk over `ws://127.0.0.1:40110`, on your own computer only.

Nice Rack is a TCI **client**. It follows your SDR program and never keys it or changes its settings, unless you turn on [TUNE Audition](#transmitting-auditions). Otherwise the only thing it ever asks of your radio is a new frequency, when you turn the main tuning knob on one of the faces. Other TCI programs such as WSJT-X or a logger keep connecting to your SDR program as before.

### Your radio: TCI, FlexRadio or Hamlib

Choose under **Your radio** in Settings (or the Welcome window on a first run):

- **SDR program over TCI** (Lyra, Thetis, ExpertSDR, ArcturusSDR…): turn on its TCI server; Nice Rack looks at `ws://127.0.0.1:40001` unless you change it.
- **FlexRadio (SmartSDR):** Nice Rack talks to a FLEX-6000 or 8000 over your network itself and follows the active slice. Leave the address empty and it finds the radio; or type its IP address. SmartSDR can stay open, and you don't need SmartSDR CAT, on Mac, Windows or Linux.
- **Other rigs through Hamlib:** start `rigctld` for your rig, for example `rigctld -m 3073 -r /dev/ttyUSB0` for an IC-7300 (`rigctl -l` lists the model numbers), and Nice Rack asks it for frequency, mode and PTT four times a second at `127.0.0.1:4532`. TUNE Audition isn't available this way; Listen only and Manual TX are.

The faces' main tuning knobs tune all three.

## Your callsign

Every KiwiSDR shows its owner the name each listener connects with. The first time you start Nice Rack, a **Welcome** window asks for your callsign. Nice Rack connects to no Kiwi, and AUDITION doesn't run, until you set it: the placeholder `KA0XYZ` has the form of a real callsign and could be someone else's.

To change it later, click the **⚙** gear and choose **Settings…**, or press a radio's **MENU** or **SETTINGS** key. The same window sets your grid square, your radio's TCI address, the Hearing test's threshold and where AUDITION looks. Everything is saved to the [settings file](#settings-file), as `clientName` for the callsign.

## The window

![The top bar: Help menu, RECORD, AUDITION, AUDIO CHECK, REPLAY, RX, your frequency and mode, Last Over, the two status lights, SETTINGS and the settings gear](../site/img/guide-top.png)

![Above every radio: station name, PINNED or AUTO, radio picker, SOLO, signal and volume](../site/img/guide-station.png)

| Control | What it does |
|---|---|
| **RECORD** | Dim when off. A red ring when armed: every Over you transmit is recorded. Solid red and pulsing while an Over is being recorded. |
| **AUDITION** | Tries up to 50 Kiwis on your current frequency and fills the radios set to Auto with the best. It shows its progress while it runs. The **▾** beside it stops a run, picks [Listen only, Manual TX or TUNE](#transmitting-auditions), picks United States, Australia or World, and opens the [Area Audition](#area-audition) settings. The key shows which transmit mode is on. |
| **AUDIO CHECK** | [How do I sound?](#audio-check-how-do-i-sound) A checklist that gets you ready, times your Over, and shows which Kiwis heard you with a play button for each. |
| **REPLAY** | Plays the selected radio's last 30 seconds again (the same as its faceplate REPLAY key). It reads **■ STOP** while anything is replaying; click it to go back to the live audio. |
| **RX** | Mutes and unmutes what you hear. |
| **Last Over: 4 heard** | Shows once an Over is recorded: how many Kiwis heard you. Click it to open that Over's folder. |
| **SETTINGS** | Opens the Settings window. In a narrow window it moves into the **⚙** gear only. |
| **⚙** (top right) | **Settings…**, **Audio Check…** (callsign, grid square, TCI address, Hearing threshold, Audition region and area), **Mute on TX** (silences the rack while you transmit; recording carries on), **Open settings folder** (where `rack.json` lives), Mouse and keys, and About. |
| **Help** (menu bar) | **Set up Nice Rack** (a checklist that turns green as you go), **Audio Check: how do I sound?**, **Every screen** (the [walkthrough](walkthrough.md#every-screen)), User guide (**F1**), How-to, Mouse and keys, Report a problem, and About Nice Rack. |
| Frequency and mode | Your radio's frequency and mode, as it reports them over TCI. |
| Radio connected, Engine running | Green when the engine has your radio over TCI, and when the window has the engine. |
| Station name above each face | Click it to open the station picker. **PINNED** means you chose the station; **AUTO** means AUDITION may change it. **SOLO** marks the radio you hear. **OVL** in red means the Kiwi is overloading. **⏳ 14 min** is the time that Kiwi's owner allows each listener before it disconnects you (orange in the last 5 minutes). The signal in dBm and the radio's volume are on the right. |
| Radio name beside it (990 ▾) | Click it to choose which radio hangs in that slot: 7760, 990, 7851, 9000D, HL2 Robyn or HL2-DUO. Any radio can go in any slot, and the same radio can fill several slots. The station stays with the slot; only the face changes. Nice Rack remembers your choice. |

## Using the rack

![One radio, the HL2-DUO, zoomed in: station name, radio picker, display, E1 volume knob, POWER key and tuning knob](../site/img/guide-face.png)

- Click anywhere on a radio that isn't a working control to select it: it becomes the **Solo** radio, the one you hear, outlined in cyan. Clicking it again leaves it selected.
- The **RX** switch in the top bar mutes and unmutes what you hear. It's remembered for next time.
- The **⚙** gear in the top-right corner holds **Settings…**, **Mute on TX**, a shortcut to the folder with your settings file, and About Nice Rack.
- Double-click a radio to zoom in on it. It fills the window and becomes the Solo radio, so you keep hearing it while the others stay silent. Double-click it again, or press **Esc**, to see the whole rack; it stays the Solo radio.
- The **Help** menu has **Set up Nice Rack**, a checklist that turns green as each step is done (engine, callsign, radio, stations, RECORD), **Every screen**, which opens the [walkthrough](walkthrough.md#every-screen), this guide (**F1**), the how-to, a summary of the mouse and keys, a link for reporting a problem, and About Nice Rack with the version, licence and credits.

![The Help menu, the settings gear menu with Mute on TX, and the radio picker open above a radio](../site/img/guide-menus.png)

![Set up Nice Rack: a checklist of five steps that turn green as they are done](../site/img/screen-setup.png)

![The Mouse and keys window from the Help menu](../site/img/screen-keys.png)

![About Nice Rack, with the version, licence and credits](../site/img/screen-about.png)

- The knobs, keys and soft keys that mean something on a KiwiSDR work, and say what they do: see [The faceplate keys and knobs](#the-faceplate-keys-and-knobs). Drag a knob or use the scroll wheel over it. Hold a key for its second job. Some controls are still drawn but don't do anything yet.
- The big main tuning knob on every face tunes your own radio: drag it or use the scroll wheel over it (10 Hz a step when dragged, 50 Hz a notch of the wheel). Your radio retunes, and the top bar and all six Kiwis follow it as they do when you turn the radio's own knob. The dial shows LOCK and won't move while you transmit or while your radio isn't connected.
- **Type a frequency** on the HL2-7851, HL2-990 and HL2-9000D: their band keys double as a number keypad (the small digit on each band key). Type kHz (`7074`), or MHz with a point (`14.074`; the point is **GENE** on the 7851 and **50** on the 9000D, and the 990 has none), then press **ENT**. The screen shows the digits as you type. **CLR** (**CLEAR** on the 7851 and 9000D) clears them, and turning the dial or 10 seconds without a key drops them. ENT tunes your radio as the dial does, and won't while you transmit or while your radio isn't connected.

![Typing 14.07 on the HL2-7851's keypad: the screen shows FREQUENCY 14.07_ MHz](../site/img/screen-keypad.png)

- Band and mode follow your radio, so the band and mode keys are lamps: they light for your radio's band and mode, and a click only selects the radio.
- Every move of your VFO retunes all six Kiwis. During an Over the frequency is held, and in split the Kiwis follow your transmit VFO while you transmit.
- Nice Rack works in **USB, LSB, CW, AM, DIGU and DIGL** (a data mode is heard as upper or lower sideband). In any other mode (FM and so on) the radios stay where they were and show "mode not supported".
- Recordings and the Hearing test always use your radio's filter, medium AGC and no noise reduction, so the six radios compare fairly, whatever each one is set to for listening.
- A radio whose Kiwi can't receive your frequency sits idle and is left out of the Hearing test.
- Powering a radio off with its power key releases its Kiwi channel at once.

## The faceplate keys and knobs

Each of the six faces is printed for a KiwiSDR: a key keeps its radio's label where that label says what it does on a Kiwi, and is relabelled or left blank where it wouldn't. These change **only what you hear from that radio**. Recordings and the Hearing test never use them, and each radio keeps its own settings when AUDITION or the picker changes its station.

| Keys and knobs | What they do |
|---|---|
| **NR**, **NR1**, **LMS** | Noise reduction (WDSP's LMS noise reduction). |
| **NR2**, **NNR**, **NR MODE** | The stronger spectral noise reduction; **NR MODE** steps off, NR, NR2. |
| **NB**, **NB1** | The Kiwi's own noise blanker, for clicks and ignition noise. It runs at the Kiwi, so it stays on during an Over and the recording's info file says so. |
| **SNB**, **NB2** | WDSP's spectral noise blanker. |
| **NOTCH**, **ANF**, **A.NCH** | Automatic notch for steady carriers. It stays off in CW, where it would notch the signal away. |
| **MN**, **NCH**, and a manual-notch **NOTCH** key | One manual notch. The **NOTCH** / **NTCH** knobs move it (turning one switches it on) and the **NOTCH W** / width knobs set its width. |
| **APF** | CW peaking filter at your CW pitch. CW only. The **APF** gain knobs set how much it lifts the note. |
| **NB** level knobs | The Kiwi's noise blanker threshold. |
| **BW**, **FIL**, **FIL/SEL** | Steps the listening width: your radio's own filter, then narrower ones (2.4k, 1.8k, 1.2k and 500 Hz in SSB; 500, 250 and 100 Hz in CW). The key lights while a radio is narrower than yours. |
| **TWIN-PBT**, **PBT LOW ◎ HIGH**, **HIGH ◎ LOW** knobs | Move the listening passband's low and high edges. **PBT CL** puts it back to your radio's filter. |
| **AGC** | Steps fast, medium, slow and long. |
| **AGC-T** knobs | The AGC's most gain, 20-120 dB (80 normally): turn it down to keep the band noise quieter between signals. **AGC OFF** switches the AGC off; **A-AGC** / **AUTO AGC** puts it back to medium at 80 dB. |
| **Z-BEAT** | Moves the strongest signal in the passband to its middle with RIT: in CW, onto your pitch. |
| **STEP**, **T.STEP**, **WHEEL** | How far a detent moves the RIT and notch knobs: 10, 50 or 100 Hz. |
| **BW LOCK** | Locks the listening width: BW, FIL, the PBT knobs and PBT CL do nothing while it is lit. |
| **SQL** knobs, **SQL** / **SQ** key | Squelch: the knob sets the level, the key switches it on and off. |
| **RIT** key and knob, **CLEAR** / **CL** | A listening offset for a caller who is off frequency. The Kiwi is not retuned; the offset is kept when you tune. Turning the knob switches RIT on. |
| **AUTO RF** (was A-LNA) | Automatic RF gain: lowers that Kiwi's gain when its signal clips and raises it again when quiet, only between Overs. |
| **OVL** (was P.AMP) | Lights when the Kiwi overloads: its own antenna input (every listener hears it) or Nice Rack's signal clipping. Click it to see which. |
| **TIME LEFT** (was TIME, WWV) | Click it for the time that Kiwi allows you; it lights in the last 5 minutes. |
| **REPLAY** (was VOICE KEYER, VK, VK REC) | Plays the last 30 seconds you heard from that radio; press again to stop. Only a radio you have listened to has anything to replay. |
| **ANT**, **RX ANT**, **INPUT** | Opens that radio's station picker: choosing a Kiwi is choosing an antenna. |
| Band keys on the HL2-7851, HL2-990 and HL2-9000D, **ENT**, **CLR** / **CLEAR** | A number keypad for typing a frequency (see [Using the rack](#using-the-rack)). The band keys still light for your radio's band. On the 990, ENT and CLR only type now, so it has RACK 1 and RACK 2. |
| **RACK 1**, **RACK 2**, **RACK 3** (were GEN 1-3) | Rack memories. Hold one to store all six stations, tap it to put them back. A station that timed you out is never reconnected. |
| **MENU**, **SETTINGS** | Open Settings. |
| **ZOOM**, **SPAN** | Zoom the scope and waterfall into the middle of the Kiwi's signal: x1, x2, x4, x8. |
| **dB SPAN**, **REF.LEV** | How many dB the scope shows above the noise: 60, 80, 100 or 40. |
| **AVG**, **PEAK HOLD**, **SPEED** / **WF SPD** | Average the scope, hold its peaks, or slow the waterfall (fast, medium, slow). |
| **VISUALS**, **EXIT** | VISUALS steps the main screen's pages; EXIT goes back to the first. |
| **DSP** | Steps the noise reduction: off, NR, NR2. |
| AF / VOLUME knobs | Press one (click without turning) to mute and un-mute that radio. A Kiwi has one receiver, so the SUB AF knobs and MUTE B work the same sound. |
| **REC** on the HL2 Robyn and HL2-DUO (was TOOLS) | Records the rack, as REC does on the other faces. On the DUO it is MENU's hold. |
| **ON AIR** (was MOX, TRANSMIT, SEND), **TX**, **TUNE** | Lamps: they light red while your radio transmits or tunes. Nice Rack never keys your radio, except for a [TUNE Audition](#transmitting-auditions) you turn on. VOX, 2-TONE and PS are blank. |

## AUDITION

AUDITION answers "which Kiwis hear this frequency best right now?"

1. It takes up to 50 candidates from the public KiwiSDR directory, in the region you picked, skipping any that need a password, that are full, that have timed you out, or that sit behind the kiwisdr.com shared proxy.
2. It listens to them about 8 at a time for about 3.5 seconds each, measuring the signal on your frequency inside your filter width.
3. It ranks them, and fills every radio set to **Auto** with the best ones, so no two radios share a Kiwi. **Pinned** radios keep their stations.

A full run takes about 25 seconds. If you key up during a run, it keeps the scores it has and finishes after you unkey. It works best with a signal on the frequency: your own Over, a beacon, a net or FT8. On a dead frequency it can only rank by noise.

### Transmitting Auditions

On a quiet frequency, Audition has nothing to compare. Under AUDITION's **▾** (or in **Settings…**) you can choose how it gets a signal. The AUDITION key always shows which one is on.

| Choice | What happens when you press AUDITION | Key shows |
|---|---|---|
| **Listen only** (default) | Compares the Kiwis on whatever is already on the frequency. Nothing is transmitted. | `LISTEN ONLY` |
| **Manual TX** | Connects a batch of Kiwis, then tells you **KEY UP AND TALK NOW** with a countdown. You key and talk, with your callsign, and unkey when told. Nice Rack never keys your radio. | `TX: MANUAL` |
| **TUNE** | Nice Rack keys your radio's TUNE carrier at low drive while the Kiwis measure it. The first time you choose it, it asks you to confirm. | `TX: TUNE` |

Both transmitting modes work in short bursts: about 8 Kiwis plus your Auto radios listen to each burst, then the radio rests while the next ones connect. Fifty Kiwis take about seven bursts. These limits can't be raised:

- No transmission lasts more than **10 seconds** (bursts are 5 seconds by default, 2 to 10 in Settings).
- The radio rests at least as long as it just transmitted.
- One Audition transmits for **60 seconds** at most.
- TUNE uses **10%** tune drive by default (1 to 25% in Settings) and puts yours back afterwards.
- TUNE listens for 2 seconds first, and doesn't transmit if the frequency is busy.

While it runs, a panel covers the window with what the radio is doing and a countdown. **Click anywhere, press Esc or press STOP** to stop at once. TUNE also stops if you key your radio, if the radio's TCI connection drops, or if you close Nice Rack. Afterwards, give your callsign. Automatic Auditions (on a band change, or when a radio is set to Auto) always only listen.

Before using TUNE, make sure your antenna, tuner and any amplifier are ready for a carrier. Your radio program must accept the standard TCI `tune` and `tune_drive` commands. If it doesn't report TUNE on within 3 seconds, the Audition stops.

### Area Audition

To hear yourself in one area, open **Settings…** (or **Area and one ear per area…** under AUDITION's **▾**):

- **Area centre** and **Within**: only Kiwis within that many miles of a grid square. Leave the centre empty to measure from your own grid square. Use it for "am I getting into Europe?" (centre `JO22`, 600 miles) or the far corner of your state.
- **One ear per area**: keeps the Auto radios at least that many miles apart, so each one hears a different place instead of six Kiwis in one city.

## Audio Check: how do I sound?

![The Audio Check after an Over: six green steps, then Heard by 4 of 6 Kiwis with a Play button for each](../site/img/screen-audio-check.png)

Press **AUDIO CHECK** in the top bar (or find it in the Help menu, the **⚙** gear and the setup checklist). One window walks you through it, each step turning green when it's done:

1. Your radio is connected over TCI (**Settings…** if not).
2. Your radio is in USB, LSB, CW or AM. Change it on the radio; Nice Rack never changes your mode.
3. The rack has stations on your frequency (**Run AUDITION** if not). AUDITION runs the way you set it: it only listens unless you chose a transmitting Audition, and the button names the mode.
4. Mute on TX is on. This one is advice, shown amber: **Turn on** silences the rack while you talk.
5. RECORD is armed (**Arm RECORD**).
6. Key up, identify and talk for 15 to 20 seconds. You key the radio yourself; the window counts the seconds and tells you when to unkey. Nice Rack never keys your radio here.

Once the Over is saved, it shows how many Kiwis heard you and lists every one, heard ones first, with how far you were over the noise or, in plain words, why a Kiwi didn't count. **▶ Play** plays that Kiwi's Recording in the rack, so you hear yourself as it heard you. **Open folder** opens the Recordings; **Check again** waits for another Over. Overs under 8 seconds get a warning, because the Hearing test needs time to be sure.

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

Recordings that fail go into `Not heard`, which is emptied after 24 hours. While recording, every radio goes back to your radio's filter and medium AGC, with noise reduction, notch, squelch and RIT off, so the files are what the Kiwi heard. The info file says why a Kiwi did or didn't count, and flags anything doubtful, such as clipping, a Kiwi overload (`adcOverflow`) or a busy noise window.

## Settings file

The first time, Nice Rack writes its settings with six radios set to Auto and no stations yet.

| | |
|---|---|
| Linux | `~/.config/nice-rack/rack.json` |
| macOS | `~/Library/Preferences/nice-rack/rack.json` |
| Windows | `%LOCALAPPDATA%\nice-rack\rack.json` |

Most of it is set from the window and the **Settings** window. These keys are worth knowing:

| Key | Meaning |
|---|---|
| `clientName` | The name every Kiwi owner sees: your callsign. Until it is set (it starts as the placeholder `"KA0XYZ"`), Nice Rack connects to no Kiwi. |
| `homeGrid` | Your Maidenhead grid square, such as `"EN52"`. Shows distances in the station picker and centres Area Audition. |
| `radio` | Which radio Nice Rack follows: `"tci"` (default), `"flex"` or `"hamlib"`. |
| `tci` | Where your SDR program's TCI server is. Default `"ws://127.0.0.1:40001"`. |
| `flexAddress` | Your FlexRadio's `host` or `host:port`. Empty (default): Nice Rack finds it on your network. |
| `hamlibAddress` | Where Hamlib's `rigctld` listens. Default `"127.0.0.1:4532"`. |
| `recordingsRoot` | Where recordings go. Default `"~/Lyra/Rack"`. |
| `auditionRegion` | `"us"`, `"au"` or `"world"`: where AUDITION looks for Kiwis. Default `"us"`. |
| `auditionRadiusMiles` | Only audition Kiwis within this many miles of `auditionGrid`, or of `homeGrid`. `0` means no limit. |
| `auditionGrid` | The centre of Area Audition, a grid square. Empty: `homeGrid`. |
| `auditionSpreadMiles` | One ear per area: Auto radios at least this many miles apart. `0` means off. |
| `listen` (on a radio) | That radio's noise keys, listening filter, AGC, squelch, RIT and AUTO RF, as the faceplate sets them. |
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

Linux and macOS, from a build folder. In one terminal, start the fake Kiwis and radio, and leave them running:

```sh
build/bin/kiwi-rack-demo-radios /tmp/demo/rack.json
```

In a second terminal:

```sh
build/bin/kiwi-rack-engine --config /tmp/demo/rack.json &
build/bin/nicerack --no-engine
```

In the fake radios' terminal or window, type `key` and press Enter to key it as if you'd pressed your PTT, and `unkey` to let go. From the first `key`, the fake Kiwis hear their signal only while you're keyed, so you can make an Over and try the [Audio Check](#audio-check-how-do-i-sound). The first `key` waits 2.5 seconds, because the Hearing test measures the quiet before you key up. The fake radio also follows the faces' dials and keypads, as a real one does.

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
| The radios don't follow my VFO | Check the mode is USB, LSB, CW, AM, DIGU or DIGL. During an Over the frequency is held until you unkey. |
| AUDITION doesn't change anything | Only radios set to **Auto** change. Click a pinned radio's name and choose Auto. |
| Every recording lands in Not heard | The far Kiwis may not hear you on that band right now. Try AUDITION while you transmit, make longer Overs, or lower `hearingThresholdDb`. |
| I hear stations that aren't my radio | That's the Solo radio's Kiwi. Switch **RX** off in the top bar to hear nothing. |
| Windows says it protected your PC | Click **More info**, then **Run anyway**. The installer isn't signed yet. |

Still stuck? [Open an issue](https://github.com/n9bc/kiwi-rack/issues) with your operating system, your SDR program and what you saw.

## Known limits

- Some faceplate controls are still drawn but don't act on a Kiwi: 288 of the 496 keys and knobs work.
- The macOS app is for Apple silicon only.
- The Windows installer isn't signed.
- The HL2-9000D's world clock pages aren't drawn; its DISP key steps past them.
- Playback inside the rack, and the CW skimmer windows on the 7760, 7851, 9000D and 990 faces, are planned but not built.
