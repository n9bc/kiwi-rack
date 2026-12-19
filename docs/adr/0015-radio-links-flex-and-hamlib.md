# Radio links: TCI, FlexRadio and Hamlib

Nice Rack followed the user's radio only over TCI (ADR 0003, 0013, 0014). TCI comes from Expert Electronics and is spoken by Lyra, Thetis, ExpertSDR and a few others, but not by FlexRadio, and not by most Icom, Yaesu, Kenwood and Elecraft rigs. Users of those radios could not use Nice Rack.

## Decision

The Rack talks to a **radio link** (`kr::radio::RadioLink`), and TCI is one of three:

| `radio` in rack.json | Link | Where | How it learns the radio's state |
|---|---|---|---|
| `"tci"` (default) | `TciClient` | `tci`, a `ws://` URL | TCI pushes changes |
| `"flex"` | `FlexClient` | `flexAddress`, `host[:port]`; empty finds the radio by its discovery broadcast on UDP 4992 | SmartSDR TCP API on port 4992: `sub slice all`, `sub tx all`, `sub radio all` push status lines |
| `"hamlib"` | `HamlibClient` | `hamlibAddress`, rigctld's `host:port` (default `127.0.0.1:4532`) | polls rigctld four times a second: `+f`, `+m`, `+t`, `+s` (and `+i` while split) |

**Every link speaks TCI to the Rack.** A link reports its radio as the TCI commands the Master VFO already understands (`vfo`, `dds`, `modulation`, `rx_filter_band`, `split_enable`, `trx`, `tune`, `tune_drive`) and takes the three the Rack sends (`vfo:0,0`, `tune:0`, `tune_drive:0`), translating both ways. `TciDiff` turns a full state into only the changes, as a TCI server would send them. So the Master VFO, the Over cycle, the face dials and TUNE Audition are unchanged, and the TCI path is byte for byte what it was.

### FlexRadio

- The **active slice** is VFO A. When another slice is the transmit slice, that is VFO B with split on, so an Over in split follows the transmit frequency as with TCI.
- `interlock state=TRANSMITTING` (or `UNKEY_REQUESTED`) is `trx`; `transmit tune=1` is `tune`; `transmit tunepower` is `tune_drive`; `transmit pitch` is the CW pitch.
- Commands: the dial sends `slice tune <active> <MHz>`; TUNE Audition sends `transmit set tunepower=<n>` and `transmit tune 1/0`.
- SmartSDR can stay open: the API takes several clients. No SmartSDR CAT is needed, on any platform.

### Hamlib (rigctld)

- Mode and passband width only; the filter's edges are made from the width (USB 100 Hz to width + 100 Hz, LSB mirrored, AM ± half). `PKTUSB`/`PKTLSB` are the data sidebands, `CWR` is CW on the lower side.
- The dial sends `+F <Hz>`.
- **No TUNE Audition**: Hamlib has no common tune carrier (`G TUNE` starts an ATU cycle on some rigs, which is not the same thing). `RadioLink::canTune()` is false, Settings offers only Listen and Manual TX, the engine refuses `"auditionTx":"tune"`, and switching to Hamlib moves a TUNE setting to Manual TX.
- A rigctld that stops answering for 3 seconds is dropped and reconnected.

### CW

All three links follow Lyra's form: `dds` is where the Kiwi centres and the filter sits at the pitch. Flex and Hamlib show the frequency of the received signal, so the link puts `dds` one pitch below it (CWU) or above it (CWL) and centres the filter on the pitch, keeping the radio's filter width.

## Testing

`tst_radiolinks` covers each protocol as pure functions, each client against a fake radio on a local socket, and the Rack following and tuning a fake rigctld and switching links. **None of it has been tried on a real FlexRadio or a real rig behind rigctld yet.** The SmartSDR status field names (`RF_frequency`, `filter_lo`, `interlock state`, `transmit tune`, `tunepower`, `pitch`) and the discovery text are from FlexRadio's published API; the first users with each radio should check the dial, split, CW and TUNE.
