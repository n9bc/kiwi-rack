# Front Ends look exactly like the user's Lyra

Every Front End must look the same as the user's Lyra today: the same spectrum, waterfall, S-meter, controls and theme. The way to guarantee that is to reuse Lyra's own drawing code rather than imitate it.

On the Mac, the user's Lyra (`macos-port` branch of n9bc/Lyra-SDR-cpp) is a SwiftUI console, "Observatory", that draws with its own Metal renderers (`Observatory/Visualization/Metal/`: `NeonSpectrumRenderer`, `WaterfallRenderer`, `TerrainRenderer`) and its own controls and theme (`Observatory/Controls/`, `Observatory/Theme/`). Its views read spectrum data through a `SpectrumSource` protocol (`copySpectrum`, `copyWaterfallRow`) rather than from the radio directly. The Mac Front Ends therefore reuse these files and supply a `SpectrumSource` that reads each Kiwi's Waterfall Stream from the engine (ADR 0010). Both projects are GPL-3.0-or-later, so the code can be shared.

SwiftUI does not run on Windows. Windows Front Ends come later and reuse upstream Lyra's Qt spectrum and waterfall code, so they match the Lyra that Windows users run.

## Consequences

- The Kiwi Waterfall Stream must be converted to the frame shape the renderers expect (4096 bins in dB, `SpectrumPump.bins`).
- Changes to Observatory's visuals should be pulled into the Rack, ideally by sharing the files rather than copying them.

## Considered Options

- **Mac only.** Simplest, but leaves out Windows, which ADR 0008 requires.
- **Rebuild the Mac look in Qt for both platforms.** One codebase, but a copy of the look rather than the same code, and it would drift from Lyra.
