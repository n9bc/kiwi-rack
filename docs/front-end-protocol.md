# Front End connection (ADR 0010)

The engine listens on `ws://127.0.0.1:40110` (`--port` changes it). Any number of screens may connect. All numbers in binary messages are little-endian.

## Engine to screen

**State** (text, JSON). Sent on connect, on every change, and five times a second:

```json
{"type":"state","armed":true,"muteOnTx":false,"solo":0,"radioConnected":true,"keyed":false,
 "recordingsRoot":"/Users/x/Lyra/Rack","clientName":"W1AW",
 "vfo":{"displayHz":7151000,"centerHz":7151700,"mode":"CWU","supported":true,"filterLowHz":-250,"filterHighHz":250},
 "frontEnds":[{"index":0,"name":"Eureka","host":"…","port":8073,"status":"receiving","detail":"",
               "poweredOn":true,"kiwiHz":7151700,"sMeterDbm":-97.4,"gain":50,"recording":false,"delaySeconds":1.2,"auto":false}],
 "lastOver":{"folder":"…","heard":["…wav"],"notHeard":["…wav"]},
 "audition":{"running":false,"done":0,"total":0,"frequencyHz":7151700,"results":0},
 "directoryStations":812}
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
- `{"cmd":"stations","index":2}`: asks for the picker list for that Front End. The reply is
  `{"type":"stations","index":2,"list":[{"name","host","port","location","antenna","snrDb","users","usersMax","miles"?,"auditionDb"?,"heldBy"?,"available"}]}`,
  auditioned stations first (by measured signal on the current band), then nearest (needs `home` in rack.json), then by directory SNR.
- `{"cmd":"pin","index":2,"host":"…","port":8073,"name":"…"}`: makes that station the Front End's Favorite and turns Auto off. Saved to rack.json.
- `{"cmd":"auto","index":2}`: hands the Front End to Audition mode (ADR 0012). Saved to rack.json.
- `{"cmd":"audition"}`: runs an Audition now. Refused only while one is already running.
- `{"cmd":"auditionStop"}`: stops a running Audition; nothing it scored is used. Also drops one waiting for the Over to end.
- `{"cmd":"auditionRestart"}`: stops any running Audition and starts a fresh one.
- `{"cmd":"callsign","value":"W1AW"}`: the callsign every Kiwi owner sees. Saved as `clientName` in rack.json and shown as `clientName` in the state. Each Kiwi uses it from its next connection; an empty value means the default, `KA0XYZ`.
- `{"cmd":"tune","hz":7151050}`: a face's main dial. Asks the SDR program to tune VFO A to that frequency (the one it shows, `vfo.displayHz`) with TCI `vfo:0,0,<hz>;`, at most 20 times a second while the dial spins, the last one never dropped. Nothing else changes until the SDR program reports the new frequency, which then comes back in the state like any other move of its VFO (ADR 0013). Refused while `keyed`, while the radio is disconnected, and before its frequency is known.
- `{"cmd":"region","value":"us"}`: where Audition looks: `us` (default), `au` or `world`. Saved as `auditionRegion` in rack.json and shown as `audition.region` in the state.

A refused command gets `{"type":"error","message":"…"}`.

## rack.json additions

- `"home": {"lat": 41.9, "lon": -88.0}` or `"homeGrid": "FN31pr"`: for distances in the picker.
- `"auto": true` on a Front End: filled by Audition. A Front End may be Auto with no host yet.
- `"directoryUrl"`: the directory to read (default `http://rx.linkfanel.net/kiwisdr_com.js`; HTTPS does not answer). Stations whose `ext_api` is 0 refuse non-browser clients and are never auditioned.
- `"auditionUsesProxy"`: Audition skips Kiwis reached through `proxy.kiwisdr.com` unless this is true (that proxy refused every connection from the user's Mac). The picker marks them with `viaProxy`.
- `"auditionRadiusMiles"`: limit Audition candidates to this distance from home (0: no limit).

The Front Ends never tune the Kiwis themselves: the frequency always comes from the SDR program (ADR 0003). The `tune` command moves the SDR program, not the Rack (ADR 0013).

## Security

The engine listens on 127.0.0.1 only, and refuses any connection that carries an `Origin` header, which every web browser sends; the Front End screens must send none. `pin` accepts only stations from the directory or already in rack.json.
