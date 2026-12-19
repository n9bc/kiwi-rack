# Build Nice Rack yourself

> [!WARNING]
> Nice Rack is beta software and a work in progress. Use it at your own risk.

Nice Rack is C++20 with Qt 6 (Quick, Quick 3D, WebSockets, Multimedia) and FFTW. WDSP is included in `third_party/wdsp` and built with everything else. The build makes four programs in `build/bin`:

| Program | What it is |
|---|---|
| `nicerack` | The window. This is what you start. |
| `kiwi-rack-engine` | The engine. The window starts it for you. |
| `kiwi-rack-demo-radios` | Six fake Kiwis and a fake radio, for trying the window anywhere. |
| `nicerack-snapshot` | Renders one faceplate to a PNG, for checks. |

## Linux

On CachyOS and other Arch-based systems the package does all of this: see [linux.md](linux.md). By hand:

```sh
sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-quick3d qt6-websockets qt6-multimedia qt6-shadertools fftw
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
build/bin/nicerack
```

Optional fonts that make the screens look as intended: `sudo pacman -S inter-font ttf-jetbrains-mono`.

## Windows

Install [MSYS2](https://www.msys2.org), open the **MSYS2 UCRT64** shell, and run:

```sh
pacman -S --needed git zip mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,pkgconf,fftw,qt6-base,qt6-declarative,qt6-quick3d,qt6-websockets,qt6-multimedia,qt6-shadertools,qt6-tools}
git clone https://github.com/n9bc/kiwi-rack.git && cd kiwi-rack
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
packaging/windows/bundle.sh build dist/NiceRack
```

`dist/NiceRack` is then the whole program, ready to copy to any Windows PC. `packaging/windows/NiceRack.iss` makes the installer from it with [Inno Setup](https://jrsoftware.org/isinfo.php). The **Windows** workflow in `.github/workflows/windows.yml` does the same on every push to `main` and for each release.

## macOS

Each release on the [Releases page](https://github.com/n9bc/kiwi-rack/releases) has `NiceRack-<version>-macos-arm64.zip` for Apple silicon Macs, and every build on GitHub makes one too (the **macOS** workflow's download). It isn't notarized by Apple yet. The first time you open it, macOS says it can't check it for malicious software. Click **Done**, then open **System Settings → Privacy & Security**, scroll down and click **Open Anyway** next to NiceRack. Or in Terminal, run `xattr -dr com.apple.quarantine` followed by the app's path (such as `/Applications/NiceRack.app`). Right-click **Open** no longer gets past this on recent macOS. To build it yourself with [Homebrew](https://brew.sh):

```sh
brew install cmake ninja qt fftw
git clone https://github.com/n9bc/kiwi-rack.git && cd kiwi-rack
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
build/bin/nicerack
```

Settings go in `~/Library/Preferences/nice-rack/rack.json` and recordings in `~/Lyra/Rack`. If this doesn't build for you, please [open an issue](https://github.com/n9bc/kiwi-rack/issues) with the error.

## Try it without a radio

```sh
build/bin/kiwi-rack-demo-radios /tmp/demo/rack.json &
build/bin/kiwi-rack-engine --config /tmp/demo/rack.json &
build/bin/nicerack --no-engine
```

## Tests

`ctest --test-dir build --output-on-failure` runs the engine's tests. They use a fake Kiwi and a scripted fake TCI radio, so they need no network and no radio.

## Where things are

| Folder | What's in it |
|---|---|
| `engine/` | Kiwi connections, TCI, WDSP, AUDITION, the Hearing test and recording. See [engine/README.md](../engine/README.md). |
| `frontend/` | The window, the six faceplates and their screens. |
| `docs/front-end-protocol.md` | How the window talks to the engine. |
| `docs/adr/` | The design decisions and why. |
| `packaging/` | The Arch package, the Linux desktop file, the Windows bundle and installer, and the Mac app. |
| `site/` | The website. |
| `third_party/wdsp/` | WDSP, see [NOTICE.md](../NOTICE.md). |
