# Nice Rack on Linux (CachyOS and other Arch-based systems)

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk.

Nice Rack on Linux is two programs that install together:

- `nicerack`, the window: the six radio faces in the rack, RECORD, AUDITION, RX, the ⚙ settings gear (with Mute on TX), the Help menu and the station picker.
- `kiwi-rack-engine`, the engine: it holds the Kiwi connections, follows your radio over TCI, and records each Over.

You only start `nicerack`. If no engine is running, the window starts one and stops it again when you close the window. Closing the window also saves any Over that is being recorded.

## Install

Download `nice-rack-<version>-1-x86_64.pkg.tar.zst` from the newest release on the [Releases page](https://github.com/n9bc/kiwi-rack/releases) and install it:

```sh
sudo pacman -U nice-rack-*.pkg.tar.zst
```

pacman installs the Qt and FFTW libraries it needs. To build the package yourself instead, from the newest code:

```sh
git clone https://github.com/n9bc/kiwi-rack.git
cd kiwi-rack/packaging/arch
makepkg -si
```

`makepkg` installs what the build needs (Qt 6 with Quick 3D, WebSockets and Multimedia, plus FFTW), builds both programs, runs the engine's tests, and installs the `nice-rack` package. Nice Rack then shows in your application menu. To remove it, run `sudo pacman -R nice-rack`.

Two optional packages make the screens match the Mac: `sudo pacman -S inter-font ttf-jetbrains-mono`.

## First start

1. In your SDR program, turn TCI on. ArcturusSDR, Lyra and other TCI programs listen on port 40001 by default.
2. Start Nice Rack from the menu, or run `nicerack` in a terminal.
3. The first time, Nice Rack writes its settings to `~/.config/nice-rack/rack.json` with six radios set to Auto, and none of them has a station yet. Press **AUDITION** to fill them, or click a radio's name above its face to pick a station by hand.
4. Before you press AUDITION, close Nice Rack and set `"clientName"` in `rack.json` to your own callsign. Every KiwiSDR owner sees it, and it starts out as `KA0XYZ`, a placeholder. See [Your callsign](user-guide.md#your-callsign).
5. To see distances in the station picker, add your grid square to `rack.json`, for example `"homeGrid": "EN52"`.

Recordings go to `~/Lyra/Rack`, one folder per Over.

## Using the rack

- Click anywhere on a radio that isn't a working control to make it the **Solo** radio, the one you hear. Double-click it to zoom in; **Esc** goes back. The **RX** switch in the top bar turns the sound on and off.
- The knobs, keys and soft keys that mean something on a Kiwi work and say what they do: power, volume, mute, RF gain, record, the noise keys, the listening width, AGC, RIT, the scope keys and more. The [user guide](user-guide.md#the-faceplate-keys-and-knobs) lists them all. Drag a knob or use the scroll wheel over it. Hold a key for its second job.
- The big main tuning knob on every face tunes your own radio: drag it or use the scroll wheel over it (10 Hz a step when dragged, 50 Hz a notch of the wheel). Your radio retunes, and the top bar and all six Kiwis follow it as they do when you turn the radio's own knob. The dial shows LOCK and won't move while you transmit or while your radio isn't connected.
- **Type a frequency** on the HL2-7851, HL2-990 and HL2-9000D: their band keys double as a number keypad (the small digit on each band key). Type kHz (`7074`), or MHz with a point (`14.074`; the point is **GENE** on the 7851 and **50** on the 9000D, and the 990 has none), then press **ENT**. The screen shows the digits as you type. **CLR** (**CLEAR** on the 7851 and 9000D) clears them, and turning the dial or 10 seconds without a key drops them. ENT tunes your radio as the dial does, and won't while you transmit or while your radio isn't connected.
- Band, mode and filter follow your radio, so those controls only select the radio.
- **Mute on TX**, in the **⚙** gear menu, silences the rack while you transmit. Recording carries on.

## Run from a build folder

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/bin/nicerack
```

With no Kiwis and no radio, you can try everything on fake ones:

```sh
build/bin/kiwi-rack-demo-radios /tmp/demo/rack.json &
build/bin/kiwi-rack-engine --config /tmp/demo/rack.json &
build/bin/nicerack --no-engine
```

## Options

- `nicerack --engine ws://host:port` connects to an engine somewhere else (the default is `ws://127.0.0.1:40110`).
- `nicerack --no-engine` never starts an engine of its own.

## Not on Linux yet

- The 9000D's world clock pages. Its DISP key steps past them.
