// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/FrontEnd.h"

#include "dsp/Fft.h"
#include "dsp/Resampler.h"

#include <QDateTime>
#include <QTimeZone>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>

namespace kr::rack {

namespace {
constexpr int kFirstRetryMs = 60 * 1000;
// At most 20 retunes a second per Kiwi while the VFO knob spins.
constexpr int kTuneGapMs = 50;
constexpr int kMaxRetryMs = 15 * 60 * 1000;
// Automatic RF gain keeps the Kiwi's I/Q peaks between these, in dB below full scale.
constexpr double kAutoGainLowDb = -30.0;
constexpr int kAutoGainStepDown = 6;
constexpr int kAutoGainStepUp = 3;
constexpr double kAutoGainWaitUp = 20.0;      // seconds of quiet before raising
constexpr int kAutoGainMax = 90;

bool isCw(DemodMode m) { return m == DemodMode::CWL || m == DemodMode::CWU; }
}  // namespace

using kr::kiwi::EndReason;
using kr::kiwi::KiwiClient;

double steadySeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

double delayFromGps(quint32 gpsSeconds, quint32 gpsNanoseconds, double packetSeconds,
                    const QDateTime &arrivalUtc) {
    if (gpsSeconds == 0 && gpsNanoseconds == 0) return -1.0;
    constexpr double kWeek = 604800.0;
    constexpr double kLeapSeconds = 18.0;     // GPS - UTC since 2017
    static const QDateTime gpsEpoch(QDate(1980, 1, 6), QTime(0, 0), QTimeZone::utc());
    const double gpsNow = gpsEpoch.msecsTo(arrivalUtc) / 1000.0 + kLeapSeconds;
    const double towNow = std::fmod(gpsNow, kWeek);
    // The stamp is the packet's first sample; it arrived with its last.
    double delay = towNow - (double(gpsSeconds) + gpsNanoseconds * 1e-9 + packetSeconds);
    if (delay < -kWeek / 2) delay += kWeek;
    if (delay > kWeek / 2) delay -= kWeek;
    return (delay > 0.0 && delay < 10.0) ? delay : -1.0;
}

FrontEnd::FrontEnd(FavoriteConfig favorite, QString clientName, double assumedDelaySeconds,
                   QObject *parent)
    : QObject(parent), favorite_(std::move(favorite)), clientName_(std::move(clientName)),
      assumedDelay_(assumedDelaySeconds) {
    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, &FrontEnd::powerOn);
    tuneGap_.setSingleShot(true);
    tuneGap_.setInterval(kTuneGapMs);
    connect(&tuneGap_, &QTimer::timeout, this, &FrontEnd::sendTune);
}

FrontEnd::~FrontEnd() {
    // The Kiwi client must go first: it may still report its end while closing.
    if (kiwi_) kiwi_->disconnect(this);
    kiwi_.reset();
}

double FrontEnd::delaySeconds() const {
    if (delays_.empty()) return assumedDelay_;
    std::vector<double> v(delays_.begin(), delays_.end());
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

void FrontEnd::powerOn() {
    if (kiwi_) return;
    if (favorite_.host.isEmpty()) {
        setStatus(Status::Off, QStringLiteral("no station yet"));
        return;
    }
    if (!haveTuning_) {
        wantOn_ = true;
        setStatus(Status::Connecting, QStringLiteral("waiting for the radio's frequency"));
        return;
    }
    // Every Kiwi owner sees the callsign: never connect as the placeholder.
    if (!isCallsignSet(clientName_)) {
        wantOn_ = true;
        setStatus(Status::Connecting, QStringLiteral("waiting for your callsign (Settings)"));
        return;
    }
    wantOn_ = false;
    kiwi_ = std::make_unique<KiwiClient>(favorite_.host, favorite_.port, clientName_);
    kiwi_->setManualGain(favorite_.manualGain);
    kiwi_->setNoiseBlanker(favorite_.listen.nb, favorite_.listen.nbThreshold);
    timeLeft_ = -1;
    connect(kiwi_.get(), &KiwiClient::timeLeft, this, [this](int seconds, int type) {
        timeLeft_ = type ? seconds : -1;
        timeLimitType_ = type;
        timeLeftAt_ = steadySeconds();
    });
    connect(kiwi_.get(), &KiwiClient::sampleRateKnown, this, &FrontEnd::onSampleRate);
    connect(kiwi_.get(), &KiwiClient::iqReceived, this, &FrontEnd::onFrame);
    connect(kiwi_.get(), &KiwiClient::ended, this, &FrontEnd::onEnded);
    setStatus(Status::Connecting);
    if (haveTuning_) applyTuning();
    kiwi_->open();
}

void FrontEnd::powerOff() {
    // Powered Off releases the Kiwi Channel at once (HANDOFF Connections).
    retry_.stop();
    tuneGap_.stop();
    wantOn_ = false;
    if (kiwi_) {
        kiwi_->disconnect(this);
        kiwi_->close();
        kiwi_.reset();
    }
    demod_.reset();
    meter_.reset();
    kiwiCenterHz_ = 0.0;
    recording_ = false;
    setStatus(Status::Off);
}

void FrontEnd::setStation(const FavoriteConfig &station) {
    const bool wasOn = poweredOn();
    powerOff();
    delays_.clear();
    nextRetryMs_ = firstRetryMs_;
    favorite_ = station;
    if (wasOn && !favorite_.host.isEmpty()) powerOn();
}

void FrontEnd::setTuning(const Tuning &tuning) {
    tuning_ = tuning;
    haveTuning_ = true;
    if (wantOn_ && !kiwi_) {
        powerOn();
        return;
    }
    applyTuning();
}

void FrontEnd::onSampleRate(double rate) {
    nextRetryMs_ = firstRetryMs_;
    // WDSP and the meter run at the nominal rate. The true rate differs by
    // about 0.01 %; drift correction is a later task.
    // The 20.25 kHz three channel mode is brought down to 12 kHz first: WDSP
    // cannot take 20.25 kHz.
    kiwiRate_ = rate > 16000 ? 20250 : 12000;
    resampler_.reset();
    if (kiwiRate_ != 12000) resampler_ = std::make_unique<kr::dsp::IqResampler>(kiwiRate_, 12000);
    demod_ = std::make_unique<kr::dsp::Demodulator>(12000);
    meter_ = std::make_unique<kr::hearing::HearingMeter>(12000);
    kiwiCenterHz_ = 0.0;
    setStatus(Status::Receiving);
    applyTuning();
}

void FrontEnd::sendTune() {
    if (!kiwi_ || kiwiCenterHz_ <= 0.0) return;
    if (kiwi_->tunedFrequencyHz() == kiwiCenterHz_) return;
    kiwi_->tune(kiwiCenterHz_);
    tuneGap_.start();
}

void FrontEnd::applyTuning() {
    if (!haveTuning_ || !kiwi_) return;
    if (!tuning_.supported) return;     // hold the last setting
    const double target = tuning_.centerHz;
    if (target < kiwi_->minFrequencyHz() || target > kiwi_->maxFrequencyHz()) {
        setStatus(Status::OutOfCoverage,
                  QStringLiteral("%1 kHz is outside this Kiwi's range").arg(target / 1000.0, 0, 'f', 3));
        return;
    }
    if (status_ == Status::OutOfCoverage)
        setStatus(demod_ ? Status::Receiving : Status::Connecting);

    // Every VFO move retunes the Kiwi itself, so its real frequency always
    // matches the Master VFO (HANDOFF Master VFO). The first move goes out at
    // once; while the knob keeps spinning, the latest frequency goes out at
    // most once per kTuneGapMs, and the last one is never dropped.
    kiwiCenterHz_ = target;
    if (!tuneGap_.isActive()) sendTune();
    offsetHz_ = 0.0;
    applyListening();
    // The Hearing test measures the Master VFO's filter, whatever is heard.
    if (meter_) meter_->setBand(offsetHz_ + tuning_.filterLowHz, offsetHz_ + tuning_.filterHighHz);
}

std::pair<double, double> FrontEnd::listeningFilter() const {
    double lo = tuning_.filterLowHz, hi = tuning_.filterHighHz;
    const ListenConfig &l = favorite_.listen;
    if (recording_ || (l.widthHz <= 0 && l.shiftHz == 0)) return {lo, hi};
    // Shift and width are in audio terms: on the lower sideband audio pitch
    // rises as the frequency falls, so the shift goes the other way.
    const double sign = lo + hi < 0 ? -1.0 : 1.0;
    const double centre = 0.5 * (lo + hi) + sign * l.shiftHz;
    const double width = l.widthHz > 0 ? l.widthHz : hi - lo;
    return {centre - 0.5 * width, centre + 0.5 * width};
}

void FrontEnd::applyListening() {
    if (!demod_ || !haveTuning_ || !tuning_.supported) return;
    // While recording, every Front End hears the Master VFO's filter with
    // medium AGC and nothing else (ADR 0007): listening and recording share
    // this demodulator.
    const bool over = recording_;
    const ListenConfig &l = favorite_.listen;
    const bool cw = isCw(tuning_.mode);
    const auto [lo, hi] = listeningFilter();
    demod_->setMode(tuning_.mode);
    demod_->setFilter(lo, hi);
    demod_->setOffset(offsetHz_ + (!over && l.rit ? l.ritHz : 0));
    demod_->setNoiseReduction(over ? 0 : l.nr);
    demod_->setAutoNotch(!over && l.notch && !cw);
    demod_->setSpectralBlanker(!over && l.snb);
    demod_->setPeakFilter(!over && l.apf && cw,
                          std::abs(tuning_.filterLowHz + tuning_.filterHighHz) / 2.0, l.apfGainDb);
    demod_->setAgc(over ? 3 : l.agc);
    demod_->setAgcTop(over ? ListenConfig{}.agcTopDb : l.agcTopDb);
    // The notch is set at an audio pitch: on the lower sideband it lies below the carrier.
    demod_->setManualNotch(!over && l.manualNotch, (lo + hi < 0 ? -1.0 : 1.0) * l.notchHz, l.notchWidthHz);
    demod_->setSquelch(over ? 0 : l.squelch);
}

void FrontEnd::setListen(const ListenConfig &listen) {
    favorite_.listen = listen;
    if (kiwi_) kiwi_->setNoiseBlanker(listen.nb, listen.nbThreshold);
    autoSince_ = steadySeconds();
    autoPeak_ = 0.0f;
    applyListening();
}

bool FrontEnd::overloaded() const {
    const double now = steadySeconds();
    return now < adcOverflowUntil_ || now < clippedUntil_;
}

int FrontEnd::timeLeftSeconds() const {
    if (timeLeft_ < 0 || !kiwi_) return -1;
    return std::max(0, timeLeft_ - int(steadySeconds() - timeLeftAt_));
}

void FrontEnd::autoGain(const kr::kiwi::SndFrame &frame, double now) {
    if (!favorite_.listen.autoRf || recording_) return;     // never during an Over
    for (const auto &s : frame.iq) autoPeak_ = std::max({autoPeak_, std::abs(s.real()), std::abs(s.imag())});
    if (autoSince_ <= 0.0) autoSince_ = now;
    if (frame.clipped && favorite_.manualGain > 0) {
        setManualGain(favorite_.manualGain - kAutoGainStepDown);
    } else if (now - autoSince_ >= kAutoGainWaitUp) {
        const double peakDb = 20.0 * std::log10(std::max(autoPeak_, 1.0f) / 32768.0);
        if (peakDb < kAutoGainLowDb && favorite_.manualGain < kAutoGainMax)
            setManualGain(std::min(favorite_.manualGain + kAutoGainStepUp, kAutoGainMax));
        else
            autoSince_ = now;
    } else {
        return;
    }
    autoSince_ = now;
    autoPeak_ = 0.0f;
}

void FrontEnd::onFrame(const kr::kiwi::SndFrame &original) {
    if (!demod_ || !meter_) return;
    emit iqFrame(original, kiwiRate_);
    kr::kiwi::SndFrame resampled;
    if (resampler_) {
        resampled = original;
        resampled.iq = resampler_->process(original.iq);
    }
    const kr::kiwi::SndFrame &frame = resampler_ ? resampled : original;
    const double now = steadySeconds();
    const double packetSeconds = double(original.iq.size()) / kiwiRate_;
    if (frame.lastGpsSolution < 253) {
        const double d = delayFromGps(frame.gpsSeconds, frame.gpsNanoseconds, packetSeconds,
                                      QDateTime::currentDateTimeUtc());
        if (d > 0) {
            delays_.push_back(d);
            if (delays_.size() > 50) delays_.pop_front();
        }
    }
    meter_->feed(frame.iq, now, frame.clipped);
    if (frame.adcOverflow) {
        adcOverflowUntil_ = now + 2.0;
        if (recording_) overAdcOverflow_ = true;
    }
    if (frame.clipped) clippedUntil_ = now + 2.0;
    autoGain(frame, now);
    if (!recording_) meter_->forgetBefore(now - 10.0);

    feedSpectrum(frame);

    std::vector<float> out = demod_->process(frame.iq);
    if (recording_) audio_.insert(audio_.end(), out.begin(), out.end());
    if (!out.empty()) emit audio(QVector<float>(out.begin(), out.end()));
}

void FrontEnd::setClientName(const QString &name) {
    clientName_ = name;
    if (wantOn_ && !kiwi_) powerOn();
}

void FrontEnd::setManualGain(int gain) {
    favorite_.manualGain = std::clamp(gain, 0, 120);
    if (kiwi_) kiwi_->setManualGain(favorite_.manualGain);
}

void FrontEnd::feedSpectrum(const kr::kiwi::SndFrame &frame) {
    // The S-meter follows the Kiwi's own reading, smoothed a little.
    sMeterDbm_ = 0.7 * sMeterDbm_ + 0.3 * frame.rssiDbm;
    constexpr int kSize = 1024;
    constexpr int kHop = kSize / 2;
    if (window_.empty()) window_ = kr::dsp::blackmanHarris(kSize);
    fftIn_.insert(fftIn_.end(), frame.iq.begin(), frame.iq.end());
    while (int(fftIn_.size()) >= kSize) {
        const std::vector<double> p = kr::dsp::powerSpectrum(fftIn_.data(), window_);
        double total = 0.0;
        for (double v : p) total += v;
        // Calibrated so the bins add up to the Kiwi's own passband reading.
        const double offset = sMeterDbm_ - 10.0 * std::log10(std::max(total, 1e-30));
        QVector<float> db(kSize);
        for (int i = 0; i < kSize; ++i)
            db[i] = float(10.0 * std::log10(std::max(p[size_t(i)], 1e-30)) + offset);
        emit spectrum(db, kiwiCenterHz_, demod_ ? double(demod_->inputRate()) : 12000.0);
        fftIn_.erase(fftIn_.begin(), fftIn_.begin() + kHop);
    }
}

void FrontEnd::onEnded(EndReason reason, const QString &detail) {
    demod_.reset();
    meter_.reset();
    kiwiCenterHz_ = 0.0;
    if (recording_) dropped_ = true;
    if (kr::kiwi::isTimeout(reason)) {
        // Never reconnect to a Station that timed the user out (ADR 0004).
        emit timedOut(favorite_.host, favorite_.port, reason);
    } else if (reason != EndReason::PasswordRequired) {
        // Full, down or dropped: try again later. The client is replaced
        // outside its own signal.
        // Each try briefly takes a channel, so wait longer after every
        // failure: 1, 2, 4 ... up to 15 minutes.
        QMetaObject::invokeMethod(this, [this] {
            kiwi_.reset();
            // Start with this wait, then double the next one. (Changing the
            // interval of a running QTimer would restart it.)
            retry_.start(nextRetryMs_);
            nextRetryMs_ = std::min(nextRetryMs_ * 2, std::max(kMaxRetryMs, firstRetryMs_));
        }, Qt::QueuedConnection);
    }
    setStatus(Status::Unavailable,
              detail.isEmpty() ? kr::kiwi::toString(reason)
                               : QStringLiteral("%1 (%2)").arg(kr::kiwi::toString(reason), detail));
}

void FrontEnd::startOver(double keyUpSeconds) {
    if (status_ != Status::Receiving || !demod_) return;
    recording_ = true;
    dropped_ = false;
    keyUp_ = keyUpSeconds;
    keyDown_ = 0.0;
    audio_.clear();
    overAdcOverflow_ = false;
    applyListening();      // the Master VFO's settings while recording (ADR 0007)
}

void FrontEnd::endOver(double keyDownSeconds) { keyDown_ = keyDownSeconds; }

std::optional<OverRecording> FrontEnd::finishOver(double thresholdDb, double tailSeconds) {
    if (!recording_ && !dropped_) return std::nullopt;
    recording_ = false;
    OverRecording r;
    r.frontEndName = favorite_.name;
    r.host = favorite_.host;
    r.port = favorite_.port;
    r.audio = std::move(audio_);
    audio_.clear();
    if (keyDown_ > 0) {
        const auto keep = size_t(std::max(0.0, keyDown_ - keyUp_ + tailSeconds) *
                                 kr::dsp::Demodulator::kOutputRate);
        if (r.audio.size() > keep) r.audio.resize(keep);
    }
    r.kiwiFrequencyHz = kiwiCenterHz_;
    r.offsetHz = offsetHz_;
    r.delaySeconds = delaySeconds();
    r.delayMeasured = delayMeasured();
    r.manualGain = favorite_.manualGain;
    r.tuning = tuning_;
    r.dropped = dropped_;
    r.adcOverflow = overAdcOverflow_;
    r.noiseBlanker = favorite_.listen.nb;
    if (meter_) {
        const double down = keyDown_ > 0 ? keyDown_ : steadySeconds();
        // Without GPS timestamps the delay is not known, only its range.
        r.hearing = r.delayMeasured
            ? meter_->evaluate(keyUp_, down, r.delaySeconds, thresholdDb)
            : meter_->evaluate(keyUp_, down, kr::hearing::HearingMeter::kUnknownMinDelay,
                               kr::hearing::HearingMeter::kUnknownMaxDelay, thresholdDb);
    }
    applyListening();      // back to how this Front End is listened to
    dropped_ = false;
    return r;
}

void FrontEnd::setStatus(Status s, const QString &detail) {
    if (status_ == s && detail_ == detail) return;
    status_ = s;
    detail_ = detail;
    emit statusChanged(s, detail);
}

}  // namespace kr::rack
