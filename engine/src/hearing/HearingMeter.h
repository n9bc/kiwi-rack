// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the Hearing test (ADR 0005).
//
// Measured on the Kiwi's I/Q before any AGC, inside the Home Radio's filter
// width, at the signal's offset from the Kiwi's centre:
//  - noise: the median power of 100 ms frames over the 2 s before key-up;
//  - signal: the 90th percentile of 100 ms frames during the Over;
//  - both windows are shifted by the Kiwi's delay, so they line up with what
//    the Kiwi actually heard.
// Energy above the noise alone cannot tell the user's signal from someone
// else's (QRM), so a Heard Receiver must also follow the keying:
//  - on: the signal is up for a good part of the Over, not one burst;
//  - off: it is gone again just after unkey, where the recording reaches that far.
#pragma once

#include <QString>

#include <complex>
#include <deque>
#include <vector>

namespace kr::hearing {

struct Result {
    double noiseDb = 0.0;
    double signalDb = 0.0;
    double snrDb = 0.0;
    bool heard = false;
    bool noiseUnreliable = false;   // QRM or a previous Over in the noise window
    bool clipped = false;           // the Kiwi clipped during the Over
    int noiseFrames = 0;
    int signalFrames = 0;
    double onFraction = 0.0;        // share of Over frames above noise + threshold - 3 dB
    double afterDb = 0.0;           // median power just after unkey
    int afterFrames = 0;
    bool goneAfterUnkey = true;     // true too when there was nothing after unkey to check
    QString reason;                 // why it was not Heard
};

class HearingMeter {
public:
    static constexpr double kFrameSeconds = 0.1;
    static constexpr double kNoiseWindowSeconds = 2.0;
    // The signal must be up for at least this share of the Over...
    static constexpr double kMinOnFraction = 0.3;
    // ...and gone in this window after unkey (seconds after unkey + delay).
    static constexpr double kAfterStart = 0.25;
    static constexpr double kAfterEnd = 0.85;

    explicit HearingMeter(double sampleRate);
    ~HearingMeter();
    HearingMeter(const HearingMeter &) = delete;
    HearingMeter &operator=(const HearingMeter &) = delete;

    // The band to measure, in Hz relative to the Kiwi's centre
    // (signal offset + the Home Radio's filter edges).
    void setBand(double lowHz, double highHz);

    // Feeds I/Q that arrived at `arrivalSeconds` (any steady clock).
    void feed(const std::vector<std::complex<float>> &iq, double arrivalSeconds, bool clipped);

    // Evaluates an Over that ran from keyUp to keyDown (same clock), for a Kiwi
    // whose audio lags by delaySeconds.
    Result evaluate(double keyUpSeconds, double keyDownSeconds, double delaySeconds,
                    double thresholdDb) const {
        return evaluate(keyUpSeconds, keyDownSeconds, delaySeconds, delaySeconds, thresholdDb);
    }
    // Note: with a measured delay the noise window ends at key-up + delay.
    // For a Kiwi whose delay is not measured, only known to lie between
    // minDelay and maxDelay: the noise window ends at the earliest possible
    // arrival, and the Over is found by trying delays across the range.
    Result evaluate(double keyUpSeconds, double keyDownSeconds, double minDelaySeconds,
                    double maxDelaySeconds, double thresholdDb) const;
    // The delay range assumed for a Kiwi without GPS timestamps.
    static constexpr double kUnknownMinDelay = 0.1;
    static constexpr double kUnknownMaxDelay = 2.0;

    // Drops frames older than this (keeps memory bounded between Overs).
    void forgetBefore(double seconds);

private:
    struct Frame {
        double time;      // arrival time of the frame's last sample
        double powerDb;
        bool clipped;
    };
    void finishFrame(double arrivalSeconds);

    double rate_;
    int frameSize_;
    double lowHz_ = 100.0;
    double highHz_ = 2800.0;
    std::vector<std::complex<double>> buffer_;
    bool bufferClipped_ = false;
    std::vector<double> window_;
    void *plan_ = nullptr;          // fftw_plan
    std::complex<double> *fftIn_ = nullptr;
    std::complex<double> *fftOut_ = nullptr;
    std::deque<Frame> frames_;
};

}  // namespace kr::hearing
