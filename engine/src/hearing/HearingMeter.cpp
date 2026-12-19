// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "hearing/HearingMeter.h"

#include <fftw3.h>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace kr::hearing {

namespace {
// FFTW's planner is not thread-safe.
std::mutex &planMutex() {
    static std::mutex m;
    return m;
}

double percentile(std::vector<double> v, double p) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const double idx = p * double(v.size() - 1);
    const size_t lo = size_t(std::floor(idx));
    const size_t hi = size_t(std::ceil(idx));
    return v[lo] + (v[hi] - v[lo]) * (idx - double(lo));
}
}  // namespace

HearingMeter::HearingMeter(double sampleRate) : rate_(sampleRate) {
    frameSize_ = std::max(16, int(std::lround(rate_ * kFrameSeconds)));
    window_.resize(size_t(frameSize_));
    for (int i = 0; i < frameSize_; ++i)
        window_[size_t(i)] = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (frameSize_ - 1));
    fftIn_ = reinterpret_cast<std::complex<double> *>(fftw_malloc(sizeof(fftw_complex) * frameSize_));
    fftOut_ = reinterpret_cast<std::complex<double> *>(fftw_malloc(sizeof(fftw_complex) * frameSize_));
    std::lock_guard lock(planMutex());
    plan_ = fftw_plan_dft_1d(frameSize_, reinterpret_cast<fftw_complex *>(fftIn_),
                             reinterpret_cast<fftw_complex *>(fftOut_), FFTW_FORWARD, FFTW_ESTIMATE);
}

HearingMeter::~HearingMeter() {
    {
        std::lock_guard lock(planMutex());
        fftw_destroy_plan(static_cast<fftw_plan>(plan_));
    }
    fftw_free(fftIn_);
    fftw_free(fftOut_);
}

void HearingMeter::setBand(double lowHz, double highHz) {
    lowHz_ = std::min(lowHz, highHz);
    highHz_ = std::max(lowHz, highHz);
}

void HearingMeter::feed(const std::vector<std::complex<float>> &iq, double arrivalSeconds,
                        bool clipped) {
    // Samples in this block arrived together; spread their times back from the
    // block's arrival so frame times stay ordered.
    const double blockSeconds = double(iq.size()) / rate_;
    for (size_t i = 0; i < iq.size(); ++i) {
        buffer_.emplace_back(iq[i].real(), iq[i].imag());
        bufferClipped_ = bufferClipped_ || clipped;
        if (int(buffer_.size()) == frameSize_) {
            const double t = arrivalSeconds - blockSeconds + double(i + 1) / rate_;
            finishFrame(t);
        }
    }
}

void HearingMeter::finishFrame(double arrivalSeconds) {
    for (int i = 0; i < frameSize_; ++i) fftIn_[i] = buffer_[size_t(i)] * window_[size_t(i)];
    fftw_execute(static_cast<fftw_plan>(plan_));
    const double binHz = rate_ / frameSize_;
    double power = 0.0;
    for (int k = 0; k < frameSize_; ++k) {
        const double f = (k <= frameSize_ / 2 ? k : k - frameSize_) * binHz;
        if (f >= lowHz_ && f <= highHz_) power += std::norm(fftOut_[k]);
    }
    frames_.push_back({arrivalSeconds, 10.0 * std::log10(power + 1e-12), bufferClipped_});
    buffer_.clear();
    bufferClipped_ = false;
}

Result HearingMeter::evaluate(double keyUp, double keyDown, double minDelay, double maxDelay,
                              double thresholdDb) const {
    // The noise window ends before the earliest possible arrival. The Over
    // is found by trying each delay in the range and taking the one whose
    // Over-length window is loudest; the after-unkey check follows it.
    double delay = minDelay;
    if (maxDelay > minDelay) {
        // The right delay puts the signal inside the window and quiet just
        // before it starts and just after it ends; too short a delay leaves
        // signal after the window, too long leaves it before.
        double best = -1e300;
        for (double d = minDelay; d <= maxDelay + 1e-9; d += 0.1) {
            std::vector<double> in, before, after;
            for (const Frame &f : frames_) {
                if (f.time > keyUp + d + kFrameSeconds && f.time <= keyDown + d) in.push_back(f.powerDb);
                else if (f.time > keyUp + d - 0.6 && f.time <= keyUp + d) before.push_back(f.powerDb);
                else if (f.time > keyDown + d + kAfterStart && f.time <= keyDown + d + kAfterEnd)
                    after.push_back(f.powerDb);
            }
            if (in.empty()) continue;
            // Means, not medians, so a window that covers more of the signal
            // scores higher than one that only mostly covers it.
            const auto mean = [](const std::vector<double> &v) {
                double sum = 0.0;
                for (double x : v) sum += x;
                return sum / double(v.size());
            };
            double edge = before.empty() ? -1e300 : mean(before);
            if (!after.empty()) edge = std::max(edge, mean(after));
            const double contrast = mean(in) - (edge > -1e299 ? edge : 0.0);
            if (contrast > best + 0.5) {     // near ties go to the shorter delay
                best = contrast;
                delay = d;
            }
        }
    }
    std::vector<double> noise, signal, after;
    Result r;
    const double noiseEnd = keyUp + minDelay;
    const double overStart = keyUp + delay + kFrameSeconds;
    const double overEnd = keyDown + delay;
    const double afterStart = keyDown + delay + kAfterStart;
    const double afterEnd = keyDown + delay + kAfterEnd;
    for (const Frame &f : frames_) {
        if (f.time > noiseEnd - kNoiseWindowSeconds && f.time <= noiseEnd) {
            noise.push_back(f.powerDb);
        } else if (f.time > overStart && f.time <= overEnd) {
            signal.push_back(f.powerDb);
            r.clipped = r.clipped || f.clipped;
        } else if (f.time > afterStart && f.time <= afterEnd) {
            after.push_back(f.powerDb);
        }
    }
    r.noiseFrames = int(noise.size());
    r.signalFrames = int(signal.size());
    r.noiseDb = percentile(noise, 0.5);
    r.signalDb = percentile(signal, 0.9);
    r.snrDb = r.signalDb - r.noiseDb;
    // A steady noise floor varies by a few dB from frame to frame; a wider
    // spread means something else (QRM, the last Over's tail) was in it.
    const int needed = int(kNoiseWindowSeconds / kFrameSeconds / 2);
    r.noiseUnreliable = r.noiseFrames < needed ||
                        percentile(noise, 0.9) - percentile(noise, 0.1) > 6.0;
    int on = 0;
    for (double p : signal) on += p >= r.noiseDb + thresholdDb - 3.0 ? 1 : 0;
    r.onFraction = signal.empty() ? 0.0 : double(on) / double(signal.size());
    r.afterFrames = int(after.size());
    r.afterDb = percentile(after, 0.5);
    // Gone after unkey: back within half the threshold of the noise.
    r.goneAfterUnkey = r.afterFrames < 3 || r.afterDb <= r.noiseDb + thresholdDb / 2.0;

    if (r.signalFrames == 0 || r.noiseFrames == 0) r.reason = QStringLiteral("no audio");
    else if (r.snrDb < thresholdDb) r.reason = QStringLiteral("below the threshold");
    else if (r.onFraction < kMinOnFraction) r.reason = QStringLiteral("only brief bursts, not the whole Over");
    else if (!r.goneAfterUnkey) r.reason = QStringLiteral("still there after unkey: another station");
    else if (r.noiseUnreliable && r.afterFrames < 3)
        r.reason = QStringLiteral("busy frequency and nothing after unkey to confirm");
    r.heard = r.reason.isEmpty();
    return r;
}

void HearingMeter::forgetBefore(double seconds) {
    while (!frames_.empty() && frames_.front().time < seconds) frames_.pop_front();
}

}  // namespace kr::hearing
