// Nice Rack: the Hearing test (ADR 0005).
//
// Measured on the Kiwi's I/Q before any AGC, inside the Home Radio's filter
// width, at the signal's offset from the Kiwi's centre:
//  - noise: the median power of 100 ms frames over the 2 s before key-up;
//  - signal: the 90th percentile of 100 ms frames during the Over;
//  - both windows are shifted by the Kiwi's delay, so they line up with what
//    the Kiwi actually heard.
#pragma once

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
};

class HearingMeter {
public:
    static constexpr double kFrameSeconds = 0.1;
    static constexpr double kNoiseWindowSeconds = 2.0;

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
                    double thresholdDb) const;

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
