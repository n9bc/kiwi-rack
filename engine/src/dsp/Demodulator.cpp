// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "dsp/Demodulator.h"

#include <wdsp.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <stdexcept>

// The CW peaking filter (iir.c) is exported by WDSP but not declared in wdsp.h.
extern "C" {
void SetRXASPCWRun(int channel, int run);
void SetRXASPCWFreq(int channel, double freq);
void SetRXASPCWBandwidth(int channel, double bw);
void SetRXASPCWGain(int channel, double gain);
}

namespace kr::dsp {

namespace {
constexpr int kMaxChannels = 32;     // WDSP's channel table (comm.h)
std::mutex channelLock;
bool channelInUse[kMaxChannels] = {};

// Channels are handed back when a Demodulator goes, so reconnecting forever
// never runs out.
int takeChannel() {
    std::lock_guard<std::mutex> lock(channelLock);
    for (int i = 0; i < kMaxChannels; ++i) {
        if (!channelInUse[i]) {
            channelInUse[i] = true;
            return i;
        }
    }
    throw std::runtime_error("out of WDSP channels");
}

void giveChannel(int channel) {
    std::lock_guard<std::mutex> lock(channelLock);
    if (channel >= 0 && channel < kMaxChannels) channelInUse[channel] = false;
}
}  // namespace

Demodulator::Demodulator(int inputRate) : inputRate_(inputRate) {
    // WDSP needs an input rate that divides 48 kHz evenly (see Resampler.h).
    if (kOutputRate % inputRate_ != 0) throw std::invalid_argument("unsupported WDSP input rate");
    channel_ = takeChannel();
    // About 43 ms of I/Q per block at 12 kHz.
    inSize_ = inputRate_ >= 20000 ? 1024 : 512;
    outSize_ = int(qint64(inSize_) * kOutputRate / inputRate_);
    in_.assign(size_t(inSize_) * 2, 0.0);
    out_.assign(size_t(outSize_) * 2, 0.0);
    OpenChannel(channel_, inSize_, outSize_, inputRate_, kOutputRate, kOutputRate,
                0 /* receive */, 0 /* stopped while configuring */, 0.010, 0.025, 0.0, 0.010,
                1 /* bfo: each exchange waits for its output */);
    SetRXAShiftRun(channel_, 1);
    SetRXAShiftFreq(channel_, 0.0);
    setMode(kr::rack::DemodMode::USB);
    setFilter(100.0, 2800.0);
    // Off, medium AGC: what a Recording uses (ADR 0007).
    setNoiseReduction(0);
    setAutoNotch(false);
    setSpectralBlanker(false);
    SetRXASPCWBandwidth(channel_, 100.0);
    setPeakFilter(false, 600.0);
    setAgc(3);
    setSquelch(0);
    SetChannelState(channel_, 1, 0);
}

Demodulator::~Demodulator() {
    SetChannelState(channel_, 0, 1);
    CloseChannel(channel_);
    giveChannel(channel_);
}

// WDSP rebuilds filters on these calls, so they are made only on a change.
void Demodulator::setMode(kr::rack::DemodMode mode) {
    if (mode_ && *mode_ == mode) return;
    mode_ = mode;
    SetRXAMode(channel_, int(mode));
}

void Demodulator::setFilter(double lowHz, double highHz) {
    if (filter_ && filter_->first == lowHz && filter_->second == highHz) return;
    filter_ = {lowHz, highHz};
    RXASetPassband(channel_, lowHz, highHz);
}

// With I and Q swapped (see process), a positive WDSP shift moves the signal down.
void Demodulator::setOffset(double offsetHz) {
    if (offset_ && *offset_ == offsetHz) return;
    offset_ = offsetHz;
    SetRXAShiftFreq(channel_, offsetHz);
}

void Demodulator::setNoiseReduction(int nr) {
    nr = std::clamp(nr, 0, 2);
    if (nr_ == nr) return;
    nr_ = nr;
    SetRXAANRRun(channel_, nr == 1 ? 1 : 0);
    SetRXAEMNRRun(channel_, nr == 2 ? 1 : 0);
}

void Demodulator::setAutoNotch(bool on) {
    if (notch_ == int(on)) return;
    notch_ = on;
    SetRXAANFRun(channel_, on ? 1 : 0);
}

void Demodulator::setSpectralBlanker(bool on) {
    if (snb_ == int(on)) return;
    snb_ = on;
    SetRXASNBARun(channel_, on ? 1 : 0);
}

void Demodulator::setPeakFilter(bool on, double pitchHz, double gainDb) {
    if (on && pitchHz != apfPitch_) {
        apfPitch_ = pitchHz;
        SetRXASPCWFreq(channel_, pitchHz);
    }
    if (on && gainDb != apfGainDb_) {
        apfGainDb_ = gainDb;
        SetRXASPCWGain(channel_, std::pow(10.0, gainDb / 20.0));
    }
    if (apf_ == int(on)) return;
    apf_ = on;
    SetRXASPCWRun(channel_, on ? 1 : 0);
}

void Demodulator::setAgc(int mode) {
    mode = std::clamp(mode, 0, 4);  // 0: off
    if (agc_ == mode) return;
    agc_ = mode;
    SetRXAAGCMode(channel_, mode);
}

void Demodulator::setAgcTop(double db) {
    db = std::clamp(db, 20.0, 120.0);
    if (agcTop_ == db) return;
    agcTop_ = db;
    SetRXAAGCTop(channel_, db);
}

void Demodulator::setManualNotch(bool on, double centreHz, double widthHz) {
    if (on && (!notchAdded_ || centreHz != notchCentre_ || widthHz != notchWidth_)) {
        notchCentre_ = centreHz;
        notchWidth_ = widthHz;
        if (notchAdded_) RXANBPEditNotch(channel_, 0, centreHz, widthHz, 1);
        else RXANBPAddNotch(channel_, 0, centreHz, widthHz, 1);
        notchAdded_ = true;
    }
    if (manualNotch_ == int(on)) return;
    manualNotch_ = on;
    RXANBPSetNotchesRun(channel_, on ? 1 : 0);
}

double Demodulator::squelchThresholdDb(int level) {
    // Level 1 opens 100 dB below full scale, level 100 at 20 dB below.
    return -100.0 + 0.8 * std::clamp(level, 0, 100);
}

void Demodulator::setSquelch(int level) {
    level = std::clamp(level, 0, 100);
    if (squelch_ == level) return;
    squelch_ = level;
    if (level > 0) SetRXAAMSQThreshold(channel_, squelchThresholdDb(level));
    SetRXAAMSQRun(channel_, level > 0 ? 1 : 0);
}

std::vector<float> Demodulator::process(const std::vector<std::complex<float>> &iq) {
    std::vector<float> audio;
    constexpr double scale = 1.0 / 32768.0;
    for (const auto &s : iq) {
        // WDSP takes the opposite spectrum sense to the Kiwi (positive
        // frequencies above the centre), so I and Q go in swapped.
        in_[size_t(filled_) * 2] = s.imag() * scale;
        in_[size_t(filled_) * 2 + 1] = s.real() * scale;
        if (++filled_ < inSize_) continue;
        filled_ = 0;
        int error = 0;
        fexchange0(channel_, in_.data(), out_.data(), &error);
        for (int i = 0; i < outSize_; ++i) audio.push_back(float(out_[size_t(i) * 2]));
    }
    return audio;
}

}  // namespace kr::dsp
