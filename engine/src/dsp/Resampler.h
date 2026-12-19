// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: a small streaming resampler for complex I/Q.
//
// Used to bring the Kiwi's 20.25 kHz three channel mode down to 12 kHz: WDSP
// only handles input rates that divide 48 kHz evenly. The Rack asks the Kiwi
// for ±5 kHz, so there is nothing above 6 kHz to alias.
#pragma once

#include <complex>
#include <vector>

namespace kr::dsp {

class IqResampler {
public:
    IqResampler(double inRate, double outRate) : step_(inRate / outRate) {}

    std::vector<std::complex<float>> process(const std::vector<std::complex<float>> &in) {
        std::vector<std::complex<float>> out;
        out.reserve(size_t(double(in.size()) / step_) + 2);
        for (const auto &s : in) {
            // Emit every output sample that falls between the previous input and this one.
            while (pos_ <= 1.0) {
                const float t = float(pos_);
                out.push_back(prev_ * (1.0f - t) + s * t);
                pos_ += step_;
            }
            pos_ -= 1.0;
            prev_ = s;
        }
        return out;
    }

private:
    double step_;
    double pos_ = 1.0;
    std::complex<float> prev_{};
};

}  // namespace kr::dsp
