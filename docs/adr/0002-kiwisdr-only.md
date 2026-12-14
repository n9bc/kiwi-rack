# KiwiSDR is the only supported Remote Receiver

We support KiwiSDR only and leave out PA3FWM's WebSDR and OpenWebRX. As far as we know, neither of those offers a raw I/Q Stream to clients: their servers demodulate and send finished audio. That would rule out Local DSP (ADR 0001), the main reason for the project. WebSDR also has no published client interface, and OpenWebRX can only tune within the band slices each station configures. Revisit this if either one starts offering I/Q to clients.
