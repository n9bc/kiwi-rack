# Front End connection (ADR 0010)

The engine listens on `ws://127.0.0.1:40110` (`--port` changes it). Any number of screens may connect. All numbers in binary messages are little-endian.

## Engine to screen

**State** (text, JSON). Sent on connect, on every change, and five times a second:

```json
{"type":"state","armed":true,"muteOnTx":false,"solo":0,"radioConnected":true,"keyed":false,
 "recordingsRoot":"/Users/x/Lyra/Rack",
 "vfo":{"displayHz":7151000,"centerHz":7151700,"mode":"CWU","supported":true,"filterLowHz":-250,"filterHighHz":250},
 "frontEnds":[{"index":0,"name":"Eureka","host":"…","port":8073,"status":"receiving","detail":"",
               "poweredOn":true,"kiwiHz":7151700,"sMeterDbm":-97.4,"gain":50,"recording":false,"delaySeconds":1.2}],
 "lastOver":{"folder":"…","heard":["…wav"],"notHeard":["…wav"]}}
```

`status` is one of `off`, `connecting`, `receiving`, `outOfCoverage`, `unavailable` (with the reason in `detail`). `displayHz` is the frequency the SDR program shows; `centerHz` is where the Kiwis are tuned (they differ by the CW pitch in CW). `keyed` is true during an Over. A Front End is recording while `recording` is true.

**Spectrum** (binary, about 23 a second per Front End):

| Offset | Type | Value |
|---|---|---|
| 0 | u8 | 1 |
| 1 | u8 | Front End index |
| 2 | u16 | reserved |
| 4 | u32 | bin count (1024) |
| 8 | f64 | centre frequency, Hz |
| 16 | f64 | span, Hz (the Kiwi's I/Q rate, about 12 kHz) |
| 24 | f32 × bins | dBm per bin, lowest frequency first |

**Audio** (binary), only for the Solo Front End, and not while keyed when Mute on TX is on:

| Offset | Type | Value |
|---|---|---|
| 0 | u8 | 2 |
| 1 | u8 | Front End index |
| 2 | u16 | reserved |
| 4 | u32 | sample rate (48000) |
| 8 | f32 × n | mono samples, ±1.0 |

## Screen to engine

Text, JSON:

- `{"cmd":"arm","on":true}`: the record button.
- `{"cmd":"muteOnTx","on":true}`
- `{"cmd":"solo","index":2}`: hear this Front End; `-1` for none.
- `{"cmd":"power","index":2,"on":false}`: Powered Off releases the Kiwi at once.
- `{"cmd":"gain","index":2,"value":60}`: the Kiwi's manual (RF) gain, 0 to 120.

The Front Ends never tune: the frequency always comes from the SDR program (ADR 0003).
