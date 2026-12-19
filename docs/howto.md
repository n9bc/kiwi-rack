# How-to: your first Overs with Nice Rack

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk. You are the control operator of your station.

From a fresh install to six recordings of your own signal, in about ten minutes. For a picture of every screen, see the [walkthrough](walkthrough.md).

You need:

- Nice Rack installed: [Linux](linux.md), [Windows](windows.md) or [macOS](building.md#macos) (see [Install](walkthrough.md#1-install-nice-rack)).
- An SDR program with a TCI server, on the same computer: Lyra, ArcturusSDR, Thetis, ExpertSDR or similar.
- A licence for the band you'll transmit on, and a clear frequency.

![The Nice Rack window: six radio faces in two racks, with the Help menu, RECORD, AUDITION, RX and the settings gear across the top](../site/img/rack-2400.jpg)

## 1. Turn on TCI in your SDR program

Switch the TCI server on. It listens on port 40001 by default, which is where Nice Rack looks. In Lyra, TCI is off until you turn it on.

## 2. Start Nice Rack once, then put in your callsign

Open Nice Rack from the application menu on Linux, the Start menu on Windows, or Applications on macOS. You only start the window: it starts the engine behind it and stops it again when you close the window.

The first time, its six radios are empty and set to Auto, and a **Welcome** window asks for your callsign. Every KiwiSDR owner sees it in their list of listeners, so Nice Rack connects to nothing until you set it. Add your grid square too, so the station picker can show distances. If your SDR program is on another computer or port, change **Radio (TCI)**. Press **Start**.

![The Welcome window: callsign, grid square, radio address, Hearing test, and where AUDITION looks](../site/img/screen-welcome.png)

You can change both later under the **⚙** gear, **Settings…**, or with a radio's **MENU** or **SETTINGS** key.

![The top bar: Help menu, RECORD, AUDITION, RX, your frequency and mode, the two status lights and the settings gear](../site/img/guide-top.png)

At the top right, **Radio connected** and **Engine running** should both turn green. If the radio light stays off, TCI isn't on yet, or the address in **Settings…** is wrong. **Help > Set up Nice Rack** shows the same steps as a checklist that turns green as you go.

## 3. Fill the rack with AUDITION

Tune your own radio to the band you'll use, then press **AUDITION**. Nice Rack tries up to 50 Kiwis on that frequency, about 8 at a time for a few seconds each, and puts the best six in the radios that are set to Auto. The button counts as it goes, and a full run takes about 25 seconds.

AUDITION ranks Kiwis by what they hear on your frequency, so it works best when there's a signal there: your own Over, a beacon, a net or FT8. The **▾** beside the button picks where to look: **United States** (the default), **Australia** or **World**, and **Area and one ear per area…** keeps it to Kiwis around one grid square, spread apart.

Please don't run AUDITION over and over: every run briefly takes a channel on dozens of volunteer-run receivers, and some of them limit how long one address may listen each day.

![The rack during AUDITION, with Kiwis in Maryland, Vermont, North Carolina, New York, Virginia and Pennsylvania](../site/img/demo-audition.jpg)

## 4. Pin the stations you like

Click a radio's station name above its faceplate to open the station picker. Choose a Kiwi by hand and the radio shows **PINNED**: it keeps that station, and the next AUDITION only changes the radios still on **Auto**. Choose **Auto (Audition picks)** to hand it back.

![Above every radio: station name, PINNED or AUTO, radio picker, SOLO, signal and volume](../site/img/guide-station.png)

## 5. Listen

Click anywhere on a faceplate that isn't a working control. That radio becomes the **Solo** radio, outlined in cyan, and it's the one you hear. The **RX** switch in the top bar turns the sound on and off. Double-click a radio to zoom in on it, and press **Esc** to go back to the whole rack.

![One radio, the HL2-DUO, zoomed in: station name, radio picker, display, E1 volume knob, POWER key and tuning knob](../site/img/guide-face.png)

The knobs and keys on each faceplate change only what you hear from that radio: power, volume (AF), RF gain, the noise keys, the listening width and more (the [user guide](user-guide.md#the-faceplate-keys-and-knobs) lists them all). They never change your recordings. Band and mode follow your own radio. The big main tuning knob tunes your radio, and all six Kiwis follow it. On the HL2-7851, HL2-990 and HL2-9000D you can also type a frequency on the band keys and press ENT.

![The HL2-990 as the Solo radio, on a Kiwi on the Massachusetts and Connecticut border](../site/img/demo-spotlight.jpg)

## 6. Arm RECORD and turn on Mute on TX

Click **RECORD**. A red ring means it's armed, and it stays armed until you click it again. Open the **⚙** gear at the top right and turn on **Mute on TX** so you don't hear yourself coming back from six places, a second or two late, while you talk.

## 7. Transmit an Over

Check the frequency is clear, identify, key up and talk (or send CW) for 15 to 20 seconds, then unkey. While you transmit, RECORD turns solid red and every powered-on radio records. A key-up from TUNE isn't counted as an Over.

Short Overs make the Hearing test less sure of itself; a few seconds is not enough.

**AUDIO CHECK** in the top bar does steps 6 to 8 with you: it checks you're ready, arms RECORD and turns on Mute on TX at a click, counts the seconds while you talk, and then shows which Kiwis heard you, how well, and a **▶ Play** button for each. See [Audio Check](user-guide.md#audio-check-how-do-i-sound).

## 8. Listen back

Each Over gets its own folder named for the UTC time and frequency, such as `2026-12-18_232801Z_7060.500kHz`, with one WAV file per Kiwi that heard you and a small JSON info file beside each.

| | |
|---|---|
| Linux and macOS | `~/Lyra/Rack` |
| Windows | `C:\Users\<you>\Lyra\Rack` |

Recordings from Kiwis that didn't really hear you go into the Over's `Not heard` folder, which empties itself after 24 hours. Copy anything you want to keep out of it.

## No radio handy?

You can try the whole window on six fake Kiwis and a fake radio. See [Try it without a radio](user-guide.md#try-it-without-a-radio).

Next: the [user guide](user-guide.md).
