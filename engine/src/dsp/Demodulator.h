// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: Local DSP for one Front End: a WDSP receive channel that turns a
// Kiwi's I/Q into audio (ADR 0001). The noise keys, AGC and squelch are for
// listening only: the Front End puts them back during an Over (ADR 0007).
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

    // Listening settings. Each is sent to WDSP only when it changes.
    // 0 off, 1 NR (WDSP's LMS noise reduction), 2 NR2 (spectral noise reduction).
    void setNoiseReduction(int nr);
    int noiseReduction() const { return nr_; }
    // Automatic notch: removes steady carriers (and so a CW signal: never in CW).
    void setAutoNotch(bool on);
    bool autoNotch() const { return notch_; }
    // Spectral noise blanker.
    void setSpectralBlanker(bool on);
    bool spectralBlanker() const { return snb_; }
    // CW peaking filter at `pitchHz` of audio.
    void setPeakFilter(bool on, double pitchHz, double gainDb = 6.0);
    bool peakFilter() const { return apf_; }
    // 1 long, 2 slow, 3 medium, 4 fast.
    void setAgc(int mode);
    int agc() const { return agc_; }
    // Mutes audio below `level`: 0 off, 1 (opens on almost anything) to 100 (only the loudest).
    /// The AGC's most gain, dB (WDSP AGC top).
    void setAgcTop(double db);
    double agcTop() const { return agcTop_; }

    /// One manual notch, centred at `centreHz` in the filter's terms (negative below the carrier).
    void setManualNotch(bool on, double centreHz, double widthHz);
    bool manualNotch() const { return manualNotch_ == 1; }

    void setSquelch(int level);
    int squelch() const { return squelch_; }
    // The squelch threshold for a level, in dB below full scale.
    static double squelchThresholdDb(int level);

    // Feeds I/Q (full scale 32768) and returns any finished mono audio.
    std::vector<float> process(const std::vector<std::complex<float>> &iq);

private:
    int channel_;
    int inputRate_;
    int inSize_;
    int outSize_;
    int nr_ = -1;
    int notch_ = -1;
    int snb_ = -1;
    int apf_ = -1;
    double apfPitch_ = -1.0;
    double apfGainDb_ = -1.0;
    int agc_ = -1;
    int squelch_ = -1;
    double agcTop_ = -1;
    int manualNotch_ = -1;
    double notchCentre_ = 0, notchWidth_ = 0;
    bool notchAdded_ = false;
    std::optional<kr::rack::DemodMode> mode_;
    std::optional<std::pair<double, double>> filter_;
    std::optional<double> offset_;
    std::vector<double> in_;
    std::vector<double> out_;
    int filled_ = 0;
};

}  // namespace kr::dsp
