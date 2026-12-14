# Lyra sets the Master VFO over TCI

The Rack follows the user's own radio: Lyra publishes its VFO over TCI, and every Front End retunes its Remote Receiver to that frequency. Front Ends do not set the frequency themselves, so the Rack always answers "how does my frequency sound elsewhere". TCI stays on the local network, as Lyra's README warns against exposing it to the internet.

## Considered Options

- **Any Front End sets the Master VFO.** Rejected for now; it can be added later as a second source.
