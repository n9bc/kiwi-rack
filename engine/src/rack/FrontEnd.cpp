#include "rack/FrontEnd.h"

#include <QDateTime>
#include <QTimeZone>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>

namespace kr::rack {

namespace {
// In-place radix-2 FFT (size a power of two).
void fft(std::vector<std::complex<double>> &a) {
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

constexpr int kFirstRetryMs = 60 * 1000;
// At most 20 retunes a second per Kiwi while the VFO knob spins.
constexpr int kTuneGapMs = 50;
constexpr int kMaxRetryMs = 15 * 60 * 1000;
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
    if (!haveTuning_) {
        wantOn_ = true;
        setStatus(Status::Connecting, QStringLiteral("waiting for the radio's frequency"));
        return;
    }
    wantOn_ = false;
    kiwi_ = std::make_unique<KiwiClient>(favorite_.host, favorite_.port, clientName_);
    kiwi_->setManualGain(favorite_.manualGain);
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
    const int nominal = rate > 16000 ? 20250 : 12000;
    demod_ = std::make_unique<kr::dsp::Demodulator>(nominal);
    meter_ = std::make_unique<kr::hearing::HearingMeter>(nominal);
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
    if (demod_) {
        demod_->setMode(tuning_.mode);
        demod_->setFilter(tuning_.filterLowHz, tuning_.filterHighHz);
        demod_->setOffset(offsetHz_);
    }
    if (meter_) meter_->setBand(offsetHz_ + tuning_.filterLowHz, offsetHz_ + tuning_.filterHighHz);
}

void FrontEnd::onFrame(const kr::kiwi::SndFrame &frame) {
    if (!demod_ || !meter_) return;
    const double now = steadySeconds();
    const double packetSeconds = double(frame.iq.size()) / demod_->inputRate();
    if (frame.lastGpsSolution < 253) {
        const double d = delayFromGps(frame.gpsSeconds, frame.gpsNanoseconds, packetSeconds,
                                      QDateTime::currentDateTimeUtc());
        if (d > 0) {
            delays_.push_back(d);
            if (delays_.size() > 50) delays_.pop_front();
        }
    }
    meter_->feed(frame.iq, now, frame.clipped);
    if (!recording_) meter_->forgetBefore(now - 10.0);

    feedSpectrum(frame);

    std::vector<float> out = demod_->process(frame.iq);
    if (recording_) audio_.insert(audio_.end(), out.begin(), out.end());
    if (!out.empty()) emit audio(QVector<float>(out.begin(), out.end()));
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
    if (window_.empty()) {
        window_.resize(kSize);
        for (int i = 0; i < kSize; ++i) {
            const double x = 2.0 * M_PI * i / (kSize - 1);
            window_[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x)
                         - 0.01168 * std::cos(3 * x);      // Blackman-Harris
        }
    }
    fftIn_.insert(fftIn_.end(), frame.iq.begin(), frame.iq.end());
    while (int(fftIn_.size()) >= kSize) {
        std::vector<std::complex<double>> x(kSize);
        for (int i = 0; i < kSize; ++i) x[i] = std::complex<double>(fftIn_[i]) * window_[i];
        fft(x);
        // Power per bin, FFT-shifted so the lowest frequency comes first.
        QVector<float> db(kSize);
        double total = 0.0;
        std::vector<double> p(kSize);
        for (int i = 0; i < kSize; ++i) {
            p[i] = std::norm(x[(i + kSize / 2) % kSize]);
            total += p[i];
        }
        // Calibrated so the bins add up to the Kiwi's own passband reading.
        const double offset = sMeterDbm_ - 10.0 * std::log10(std::max(total, 1e-30));
        for (int i = 0; i < kSize; ++i)
            db[i] = float(10.0 * std::log10(std::max(p[i], 1e-30)) + offset);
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
    // Noise reduction and notch off while recording (ADR 0007).
    savedCleanup_ = demod_->cleanup();
    demod_->setCleanup(false);
}

void FrontEnd::endOver(double keyDownSeconds) { keyDown_ = keyDownSeconds; }

std::optional<OverRecording> FrontEnd::finishOver(double thresholdDb) {
    if (!recording_ && !dropped_) return std::nullopt;
    recording_ = false;
    OverRecording r;
    r.frontEndName = favorite_.name;
    r.host = favorite_.host;
    r.port = favorite_.port;
    r.audio = std::move(audio_);
    audio_.clear();
    r.kiwiFrequencyHz = kiwiCenterHz_;
    r.offsetHz = offsetHz_;
    r.delaySeconds = delaySeconds();
    r.delayMeasured = delayMeasured();
    r.manualGain = favorite_.manualGain;
    r.tuning = tuning_;
    r.dropped = dropped_;
    if (meter_) {
        r.hearing = meter_->evaluate(keyUp_, keyDown_ > 0 ? keyDown_ : steadySeconds(),
                                     r.delaySeconds, thresholdDb);
    }
    if (demod_) demod_->setCleanup(savedCleanup_);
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
