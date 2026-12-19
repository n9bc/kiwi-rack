# Walkthrough: set up Nice Rack, then every screen

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk. **Not every button works yet:** More than half the faceplate controls (288 of 496 keys and knobs) work a Kiwi. The rest, such as the mode and transmit keys, are lamps that follow your own radio, are left to your radio, or aren't built yet, so pressing them does nothing. Things on these screens may change between versions.

This page has two parts. **[Set up](#set-up)** takes you from the download to a rack that follows your radio. **[Every screen](#every-screen)** shows each window and menu in Nice Rack and says what everything on it does.

The screenshots were taken on Linux with the six fake Kiwis that come with Nice Rack (see [Try it without a radio](user-guide.md#try-it-without-a-radio)). Windows and macOS look the same.

- [Set up](#set-up)
  - [1. Install Nice Rack](#1-install-nice-rack)
  - [2. Turn on TCI in your SDR program](#2-turn-on-tci-in-your-sdr-program)
  - [3. Start Nice Rack and fill in the Welcome window](#3-start-nice-rack-and-fill-in-the-welcome-window)
  - [4. Check the two lights](#4-check-the-two-lights)
  - [5. Fill the rack with AUDITION](#5-fill-the-rack-with-audition)
  - [6. Ready for your first Over](#6-ready-for-your-first-over)
- [Every screen](#every-screen)
  - [The rack](#the-rack)
  - [The top bar](#the-top-bar)
  - [AUDITION's menu](#auditions-menu)
  - [The Audio Check](#audio-check)
  - [The strip above each radio](#the-strip-above-each-radio)
  - [The station picker](#the-station-picker)
  - [The radio picker](#the-radio-picker)
  - [A radio, zoomed in](#a-radio-zoomed-in)
  - [The Settings window](#the-settings-window)
  - [The ⚙ gear menu](#the--gear-menu)
  - [The Help menu](#the-help-menu)
  - [Mouse and keys](#mouse-and-keys)
  - [About Nice Rack](#about-nice-rack)
  - [Messages on the faces](#messages-on-the-faces)

## Set up

You need:

- A computer running Linux (CachyOS or another Arch-based system), Windows 10 or 11, or macOS 13 or later on Apple silicon.
- An SDR program with a TCI server on the same computer: Lyra, ArcturusSDR, Thetis, ExpertSDR or anything else that speaks TCI.
- An internet connection, for the KiwiSDRs.
- Your callsign. Nice Rack shows it to every KiwiSDR owner.

### 1. Install Nice Rack

Download the newest release, [0.9.0-beta.2](https://github.com/n9bc/kiwi-rack/releases/tag/v0.9.0-beta.2), or any release from the [Releases page](https://github.com/n9bc/kiwi-rack/releases). Betas are marked as pre-releases.

| | |
|---|---|
| **CachyOS and other Arch-based Linux** | Download `nice-rack-….pkg.tar.zst` and run `sudo pacman -U nice-rack-*.pkg.tar.zst`. Nice Rack shows in your application menu. Full steps: [linux.md](linux.md). |
| **Windows 10 and 11** | Download `NiceRack-…-setup.exe` and run it. If SmartScreen says it "protected your PC", click **More info**, then **Run anyway**: the installer isn't signed yet. There is also a zip with no installer. Full steps: [windows.md](windows.md). |
| **macOS (Apple silicon)** | Download `NiceRack-…-macos-arm64.zip`, unzip it and drag **NiceRack** to Applications. It isn't notarized by Apple yet. The first time you open it, macOS says it can't check it for malicious software. Click **Done**, then open **System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to NiceRack. Or in Terminal, run `xattr -dr com.apple.quarantine` followed by the app's path (such as `/Applications/NiceRack.app`). Right-click **Open** no longer gets past this on recent macOS. Or [build it yourself](building.md#macos). |

### 2. Turn on TCI in your SDR program

Nice Rack follows your radio over TCI, so your SDR program's TCI server has to be on. Find its TCI setting (usually in its setup or options window), switch the server on and note its port. Most programs use **40001**, which is where Nice Rack looks.

- **Lyra:** TCI is off until you turn it on.
- **Another computer or another port:** that's fine. You'll put the address in the Welcome window in the next step, such as `ws://192.168.1.20:40001`.

Nice Rack is a TCI client like WSJT-X or a logger, and they can all connect at the same time. It never keys your radio unless you turn on TUNE Audition (see [AUDITION](user-guide.md#transmitting-auditions)). It retunes it only when you turn a face's main tuning knob or type a frequency on a face's keypad.

### 3. Start Nice Rack and fill in the Welcome window

Open **Nice Rack** from the application menu (Linux), the Start menu (Windows) or Applications (macOS). You only start the window: it starts the engine behind it and stops it again when you close the window.

The first time, the **Welcome to Nice Rack** window opens by itself:

![The Welcome window: callsign, grid square, radio address, Hearing test, and where AUDITION looks](../site/img/screen-welcome.png)

| Field | What to put in |
|---|---|
| **Callsign** | Your own callsign. Every KiwiSDR owner sees it in their list of listeners. Nice Rack connects to no Kiwi until it is set. |
| **Grid square** | Your Maidenhead locator, such as `EN52`. It gives the station picker its distances and Area Audition its centre. You can leave it empty. |
| **Radio (TCI)** | Where your SDR program's TCI server is. Leave `ws://127.0.0.1:40001` if it's on this computer on the usual port. |
| **Hearing test** | How far over the noise your signal must be for a recording to count as heard. 15 dB is a good start. |
| **Audition** | Where AUDITION looks for Kiwis. The defaults (United States, no area) are fine for a first run. See [The Settings window](#the-settings-window). |

Press **Start**. It stays greyed out, with "Enter your callsign to start", until there is a callsign. Everything is saved to the settings file, and you can change it later with **SETTINGS** in the top bar or the **⚙** gear's **Settings…**. The Welcome window ends by pointing you at **AUDIO CHECK** for when the rack is ready.

### 4. Check the two lights

At the top right of the window, two lights should turn green:

- **Radio connected**: the engine has your SDR program over TCI. Your frequency and mode appear in the middle of the top bar.
- **Engine running**: the window has the engine.

If **Radio connected** stays red, TCI isn't on, or the address in **Settings…** is wrong. If **Engine running** stays red, see [Troubleshooting](user-guide.md#troubleshooting).

You can check every step at once in **Help > Set up Nice Rack**. Each step turns green when it's done, and the buttons beside them open Settings, run AUDITION and arm RECORD. When they're all green, its **AUDIO CHECK** button takes you on to your first Over:

![Set up Nice Rack: the engine, your callsign, your radio, stations on the radios and RECORD, each with a green tick when done](../site/img/screen-setup.png)

### 5. Fill the rack with AUDITION

The first time, the six radios have no stations and are set to **Auto**. Tune your own radio to the band you'll use, ideally where there's a signal (your own Over, a beacon, a net or FT8), and press **AUDITION**. It tries up to 50 Kiwis, about 8 at a time, and puts the best in every radio set to Auto. A full run takes about 25 seconds.

Please don't run AUDITION over and over: each run briefly takes a channel on dozens of volunteer-run receivers.

### 6. Ready for your first Over

The rack is set up. Next:

- Click a radio to hear it, and pin the stations you like (see [The station picker](#the-station-picker)).
- Press **AUDIO CHECK** to find out how you sound. It checks that you're ready, arms RECORD and turns on Mute on TX if you want, times your first Over, then shows which Kiwis heard you with a play button for each (see [The Audio Check](#audio-check)).

The [how-to](howto.md) walks through your first Overs and where the recordings go.

## Every screen

### The rack

![The whole window: the top bar over two racks of three radios each](../site/img/screen-rack.jpg)

The window is a top bar over two racks of three radios. Each radio is one public KiwiSDR somewhere else, and all six follow your own radio's frequency and mode.

- **Click** a radio anywhere off its controls to make it the **Solo** radio, outlined in cyan. It's the one you hear.
- **Double-click** a radio to [zoom in](#a-radio-zoomed-in).
- The knobs and keys on each face work that radio's Kiwi. The [user guide](user-guide.md#the-faceplate-keys-and-knobs) lists every one.
- Make the window bigger or smaller and the rack scales to fit.

### The top bar

![The top bar: Help menu, RECORD, AUDITION, AUDIO CHECK, REPLAY, RX, your frequency and mode, Last Over, the two status lights, SETTINGS and the settings gear](../site/img/guide-top.png)

From left to right:

| | |
|---|---|
| **Help** | The [Help menu](#the-help-menu), in the menu bar above. |
| **RECORD** | Click to arm. Dim and "Off" when off, a red ring when armed, solid red and pulsing while an Over is being recorded. Every powered-on radio records each Over you transmit. |
| **AUDITION** | Tries up to 50 Kiwis on your frequency and fills the radios set to Auto with the best ones. While it runs it shows a bar and a count, such as "Audition 18/50". |
| **▾** | [AUDITION's menu](#auditions-menu). |
| **AUDIO CHECK** | [The Audio Check](#audio-check): how do I sound? Lit while its window is open. |
| **REPLAY** | Plays the last 30 seconds you heard from the selected (Solo) radio again, the same as that radio's own REPLAY key. It reads **■ STOP** while a replay or a Recording plays; click it to go back to the live audio. |
| **RX** | Mutes and unmutes what you hear. Remembered for next time. |
| Frequency and mode | Your radio's frequency and mode, as it reports them over TCI. The mode turns orange when Nice Rack can't follow it (FM, for example). |
| **Last Over: 4 heard** | Shows after an Over is recorded: how many Kiwis heard you. Click it to open that Over's folder. |
| **Radio connected**, **Engine running** | Green when the engine has your radio, and when the window has the engine. |
| **SETTINGS** | [The Settings window](#the-settings-window). |
| **⚙** | The [gear menu](#the--gear-menu). |

In a narrow window the top bar squeezes: the lights read just **Radio** and **Engine** (hover for the whole sentence), Last Over drops its first words, and below about 1200 points wide SETTINGS is only in the **⚙** gear.

### AUDITION's menu

![The menu beside AUDITION: Stop Audition, United States, Australia, World, and Area and one ear per area](../site/img/screen-audition-menu.png)

The **▾** beside AUDITION opens:

| | |
|---|---|
| **Stop Audition** | Stops a run. Nothing it scored is used. |
| **United States**, **Australia**, **World** | Where AUDITION looks. The tick shows the one in use. |
| **Area and one ear per area…** | Opens [Settings](#the-settings-window) at the Audition settings: keep to Kiwis near one grid square, and keep the Auto radios apart. |

<a id="audio-check"></a>
### The Audio Check

![The Audio Check after an Over: six green steps, then Heard by 4 of 6 Kiwis, each Kiwi with its signal over the noise and a Play button](../site/img/screen-audio-check.png)

**AUDIO CHECK** in the top bar (also in the Help menu, the **⚙** gear and the setup checklist) answers "how do I sound?" in one window. Each step turns green when it's done:

| | |
|---|---|
| **1. Your radio is connected** | Nice Rack has your SDR program over TCI. If not, **Settings…** opens the TCI address. |
| **2. USB, LSB, CW or AM** | Your radio is in a mode Nice Rack can hear. Change it on the radio: Nice Rack doesn't change your mode. |
| **3. The rack has stations** | At least one radio is receiving. **Run AUDITION** finds some. It runs the way AUDITION is set: it listens only unless you chose a transmitting Audition, and the button says which. |
| **4. Mute on TX** (advised, amber until on) | **Turn on** silences the rack while you talk. Recordings carry on. |
| **5. RECORD is armed** | **Arm RECORD** arms it. |
| **6. Key up and talk** | You key your radio yourself, with your PTT, foot switch or key, give your callsign and talk for 15 to 20 seconds. The step counts the seconds with a bar and tells you when to unkey. A TUNE carrier isn't an Over, and it says so. |

Nice Rack never keys your radio during the Audio Check. The only time Nice Rack ever keys it is a TUNE Audition, and only when you chose TUNE yourself.

When the Over is saved, the window shows **Heard by 4 of 6 Kiwis** and lists every Kiwi, the ones that heard you first: how far your signal was over the noise ("46 dB over the noise (strong, easy copy)"), or in plain words why it didn't count ("Only 13 dB over the noise; the Hearing test needs 15"). **▶ Play** plays that Kiwi's Recording in the rack, so you hear yourself as that Kiwi heard you; press it again, or **■ STOP** in the top bar, to go back to the live audio. An Over under 8 seconds gets a warning, because the Hearing test needs time to be sure.

**Open folder** opens the Over's Recordings. **Check again** waits for another Over.

### The strip above each radio

![Above every radio: station name, PINNED or AUTO, radio picker, SOLO, signal and volume](../site/img/guide-station.png)

| | |
|---|---|
| Station name | The Kiwi this radio listens to. Click it to open [the station picker](#the-station-picker). |
| **PINNED** or **AUTO** | PINNED: you chose this station and it stays. AUTO: AUDITION may change it. |
| Radio name (**7760 ▾**) | Which radio face hangs in this slot. Click it for [the radio picker](#the-radio-picker). |
| **SOLO** | This is the radio you hear. **SOLO, MUTED** means its AF knob is pressed to mute. |
| **OVL** | Red when this Kiwi is overloading. |
| **⏳ 14 min** | How long this Kiwi's owner lets each listener stay. Orange in the last 5 minutes. |
| **REC** | This radio is recording an Over. |
| **-110 dBm**, **Vol 50** | The signal this Kiwi hears on your frequency, and this radio's volume. |

### The station picker

![The station picker for radio 1: Auto switch, search box, Run Audition, and a list of stations with audition score, listed SNR, distance and users](../site/img/screen-picker.png)

Click a station name above a radio, or press its **ANT**, **RX ANT** or **INPUT** key.

| | |
|---|---|
| **Station for radio 1**, **Now:** | Which radio you are choosing for, and the Kiwi it has now. |
| **Auto (Audition picks)** | On: AUDITION chooses this radio's station. Off: the radio is pinned to the station it has now. |
| Search box | Filters by name, place or antenna. |
| **Run Audition** | Starts AUDITION from here, and shows its progress. |
| The list | The 60 best stations for your frequency. Each shows its last **audition** score (— if it hasn't been auditioned), its **listed SNR** from the KiwiSDR directory, its **distance** from your grid square, and how many **users** it has of how many it allows. |
| **Pin** | Puts that station on this radio and pins it. |
| **Pinned**, **On radio 5**, **Full** | It's this radio's pinned station, it's already on another radio (Nice Rack never puts one Kiwi on two radios), or it has no free channel. |
| **Done** | Closes the picker. So does **Esc**. |

### The radio picker

![The radio picker open above a slot: 7760, 990, 7851, 9000D, HL2 Robyn and HL2-DUO](../site/img/screen-radio-picker.png)

Click the radio name beside the station name (such as **7760 ▾**) to choose which face hangs in that slot: **7760**, **990**, **7851**, **9000D**, **HL2 Robyn** or **HL2-DUO**. Any face can go in any slot, and the same face can fill several. The station stays with the slot; only the face changes. Nice Rack remembers your choice.

### A radio, zoomed in

![The HL2 Robyn zoomed in to fill the window, with "Double-click the radio or press Esc to see the whole rack" at the bottom](../site/img/screen-zoom.jpg)

Double-click a radio and it fills the window. It becomes the Solo radio, so you keep hearing it while the others stay silent. Every control is big enough to use easily:

- Drag a knob or use the scroll wheel over it. Hold a key for its second job.
- The big main tuning knob tunes your own radio: 10 Hz a step when you drag it, 50 Hz a notch of the wheel. Your radio retunes, and the top bar and all six Kiwis follow it. It shows **LOCK** and won't move while you transmit or while your radio isn't connected.
- On the HL2-7851, HL2-990 and HL2-9000D the band keys are also a number keypad: type `7074` (kHz) or `14.074` (MHz) and press **ENT** to tune your radio there. The screen shows what you type; **CLR** or **CLEAR** clears it.

![Typing 14.07 on the HL2-7851's keypad](../site/img/screen-keypad.png)

- Band and mode keys are lamps that light for your radio's band and mode. **ON AIR**, **TX** and **TUNE** light while your radio transmits or tunes.

Double-click again, or press **Esc**, to see the whole rack. The radio stays the Solo radio.

### The Settings window

![The Settings window: callsign, grid square, radio address, Hearing test, and the Audition region, area centre, radius and one ear per area](../site/img/screen-settings.png)

Open it with **SETTINGS** in the top bar, from the **⚙** gear, **Settings…**, from **Area and one ear per area…** in AUDITION's menu, or with any radio's **MENU** or **SETTINGS** key. It's the same window as the Welcome window.

| | |
|---|---|
| **Callsign** | The name every Kiwi owner sees. Each Kiwi uses a new callsign from its next connection. |
| **Grid square** | Your Maidenhead locator: distances in the station picker, and the centre of Area Audition when the area centre is empty. |
| **Radio (TCI)** | Your SDR program's TCI address. A new address reconnects at once. |
| **Hearing test** | dB over the noise that counts as heard. Lower it if good recordings land in `Not heard`. |
| **Region** | United States, Australia or World. |
| **Area centre** | A grid square to audition around, such as `JO22` to hear yourself in Europe. Empty: your own grid square. |
| **Within** | Only Kiwis within this many miles of the area centre. 0: anywhere in the region. |
| **One ear per area** | Keeps the Auto radios at least this many miles apart, so each hears a different place. 0: off, the loudest win. |
| **Cancel**, **Save** | Save writes everything to the [settings file](user-guide.md#settings-file). |

### The ⚙ gear menu

![The gear menu: Settings, Audio Check, Mute on TX, Open settings folder, Mouse and keys, and About Nice Rack](../site/img/screen-gear-menu.png)

| | |
|---|---|
| **Settings…** | [The Settings window](#the-settings-window). |
| **Audio Check…** | [The Audio Check](#audio-check). |
| **Mute on TX** | Silences the rack while you transmit, so you don't hear yourself coming back late from six places. Recording carries on. |
| **Open settings folder (rack.json)** | Opens the folder with the settings file, for a backup or a hand edit. Close Nice Rack before you edit it. |
| **Mouse and keys**, **About Nice Rack** | The same windows as in the Help menu. |

### The Help menu

![The Help menu: Set up Nice Rack, Audio Check, Walkthrough of every screen, User guide, How-to, Mouse and keys, Report a problem, About Nice Rack](../site/img/screen-help-menu.png)

| | |
|---|---|
| **Set up Nice Rack** | The [setup checklist](#4-check-the-two-lights): five steps that turn green as they're done, then an **AUDIO CHECK** button. |
| **Audio Check: how do I sound?** | [The Audio Check](#audio-check). |
| **Every screen** | Opens this page. |
| **User guide** (**F1**) | The full [user guide](user-guide.md). |
| **How-to** | [Your first Overs](howto.md). |
| **Mouse and keys** | [Mouse and keys](#mouse-and-keys). |
| **Report a problem** | Opens a new issue on GitHub. |
| **About Nice Rack** | [About Nice Rack](#about-nice-rack). |

### Mouse and keys

![The Mouse and keys window](../site/img/screen-keys.png)

A one-page summary of how to drive the rack with the mouse and keyboard: click, double-click, drag and scroll, the keys that change only what you hear, **Esc** and **F1**.

### About Nice Rack

![About Nice Rack, with the version, licence and credits](../site/img/screen-about.png)

The version you are running (give it when you report a problem), the licence, the credits and a link to the project.

### Messages on the faces

A radio that isn't receiving shows why, in a label across its face:

| | |
|---|---|
| **Waiting for the engine** | The window is starting the engine, or lost it. |
| **Connecting: waiting for your callsign (Settings)** | Put your callsign in [Settings](#the-settings-window). Nice Rack connects to no Kiwi until it is set. |
| **Connecting: waiting for the radio's frequency** | Your SDR program isn't connected over TCI yet, or hasn't sent its frequency. |
| **Connecting** | It's reaching its Kiwi. |
| **Off: no station yet** | This radio has no station. Press AUDITION, or pick one in [the station picker](#the-station-picker). |
| **Off** | Its power key is off, so its Kiwi channel is free for someone else. |
| **Unavailable: full** (or **inactivity timeout**, **IP time limit**, **down**, **password required**) | Its Kiwi can't be used now. Nice Rack tries a full or dropped Kiwi again after 1 minute, then 2, 4 and so on up to 15, and never reconnects to one that timed you out. Pick another station, or press AUDITION. |
| **Out of coverage: 50313.000 kHz is outside this Kiwi's range** | That Kiwi doesn't cover your frequency. It sits out until you tune back. |
| **Not following: Kiwis can't do FM** | Your radio is in a mode Nice Rack doesn't follow. The radios hold their last setting until you go back to USB, LSB, CW, AM, DIGU or DIGL. |

Next: [the how-to](howto.md) for your first Overs, or [the user guide](user-guide.md) for everything else.
