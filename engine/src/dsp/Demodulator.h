// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: Local DSP for one Front End: a WDSP receive channel that turns a
// Kiwi's I/Q into audio (ADR 0001). AGC is fixed at medium (ADR 0007).
#pragma once

#include "rack/MasterVfo.h"

#include <complex>
#include <optional>
#include <utility>
#include <vector>

namespace kr::dsp {

class Demodulator {
public:
    static constexpr int kOutputRate = 48000;

    // inputRate: the Kiwi's I/Q rate, rounded (12000 or 20250).
    explicit Demodulator(int inputRate);
    ~Demodulator();
    Demodulator(const Demodulator &) = delete;
    Demodulator &operator=(const Demodulator &) = delete;

    int inputRate() const { return inputRate_; }

    void setMode(kr::rack::DemodMode mode);
    void setFilter(double lowHz, double highHz);
    // Moves a signal `offsetHz` above the Kiwi's centre down to the centre, so
    // small VFO moves need no Kiwi retune.
    void setOffset(double offsetHz);

    // Noise reduction and notch (ADR 0007): switched off while recording.
    void setCleanup(bool on);
    bool cleanup() const { return cleanup_; }

    // Feeds I/Q (full scale 32768) and returns any finished mono audio.
    std::vector<float> process(const std::vector<std::complex<float>> &iq);

private:
    int channel_;
    int inputRate_;
    int inSize_;
    int outSize_;
    bool cleanup_ = false;
    std::optional<kr::rack::DemodMode> mode_;
    std::optional<std::pair<double, double>> filter_;
    std::optional<double> offset_;
    std::vector<double> in_;
    std::vector<double> out_;
    int filled_ = 0;
};

}  // namespace kr::dsp
