# The Rack is a companion app beside the SDR program, on Mac and Windows

The Rack always runs on the same computer as the user's SDR program, so TCI and the Home Radio's audio never leave the machine. It is a separate companion app rather than part of Lyra, so that it also works with other SDR programs that have a TCI server. The user's main setup is a custom Lyra build on a Mac, but the Rack must also work on Windows. It therefore relies only on standard TCI (frequency, carrier, mode, filter width, transmit state, receive audio), and bundles its own WDSP build instead of borrowing the SDR program's. Anything only the custom Lyra adds is an optional extra that the Rack detects by probing with a command (Lyra announces itself as `ExpertSDR3` / `SunSDR2PRO`, so the handshake cannot identify it), and never needs.

After version 1, two extras are added to the user's custom Lyra and offered upstream to Lyra's author: a TCI command that lets Lyra's record button arm the Rack, and a TCI transmit-audio output that gives each Over a reference Recording of the processed transmit audio.

## Considered Options

- **Build the Rack into Lyra.** Rejected so the Rack can be used with other SDR programs.
