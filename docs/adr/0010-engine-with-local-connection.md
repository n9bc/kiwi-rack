# One engine process with a local connection for the Front Ends

The Rack is one engine process that does all the work: the six Kiwi connections, WDSP, TCI, the Hearing test and recording. It offers a local connection (control and state as JSON over a WebSocket; audio and waterfall data as a local stream) that the Front Ends plug into. The Front Ends are built separately and their technology is still unknown, so this lets any Front End (SwiftUI on the Mac, Qt on Windows; ADR 0011) work with the engine without the engine changing.

Inside the engine, each Remote Receiver has its own connection task and its own WDSP channel on its own thread. Each Kiwi stream and the Home Radio's TCI audio run on separate clocks, so each live stream has a jitter buffer and an adaptive resampler before it reaches the sound card.

## Considered Options

- **Build the engine into each Front End.** Rejected: it would tie the engine to whatever the Front Ends are written in.
