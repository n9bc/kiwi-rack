// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: a small in-place radix-2 FFT for spectra and scoring.
#pragma once

#include <cmath>
#include <complex>
#include <utility>
#include <vector>

namespace kr::dsp {

// In-place forward FFT; the size must be a power of two.
inline void fft(std::vector<std::complex<double>> &a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * M_PI / double(len);
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Blackman-Harris window of the given size.
inline std::vector<double> blackmanHarris(int size) {
    std::vector<double> w(static_cast<size_t>(size));
    for (int i = 0; i < size; ++i) {
        const double x = 2.0 * M_PI * i / (size - 1);
        w[size_t(i)] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x)
                       - 0.01168 * std::cos(3 * x);
    }
    return w;
}

// Power per bin of a windowed block, FFT-shifted (lowest frequency first).
inline std::vector<double> powerSpectrum(const std::complex<float> *iq, const std::vector<double> &window) {
    const size_t n = window.size();
    std::vector<std::complex<double>> x(n);
    for (size_t i = 0; i < n; ++i) x[i] = std::complex<double>(iq[i]) * window[i];
    fft(x);
    std::vector<double> p(n);
    for (size_t i = 0; i < n; ++i) p[i] = std::norm(x[(i + n / 2) % n]);
    return p;
}

}  // namespace kr::dsp
