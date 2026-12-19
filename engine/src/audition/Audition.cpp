// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "audition/Audition.h"

#include "dsp/Fft.h"

#include <QLoggingCategory>

#include <algorithm>
#include <cmath>

namespace kr::audition {

namespace {
Q_LOGGING_CATEGORY(lcAud, "rack.audition")
constexpr int kSize = 1024;

double percentile(std::vector<double> v, double q) {
    if (v.empty()) return 0.0;
    const size_t k = std::min(v.size() - 1, size_t(q * double(v.size() - 1) + 0.5));
    std::nth_element(v.begin(), v.begin() + long(k), v.end());
    return v[k];
}
}  // namespace

Scorer::Scorer(int sampleRate, double filterLowHz, double filterHighHz, bool peak)
    : rate_(sampleRate), lo_(filterLowHz), hi_(filterHighHz), peak_(peak),
      window_(kr::dsp::blackmanHarris(kSize)) {}

void Scorer::feed(const std::vector<std::complex<float>> &iq, double rssiDbm) {
    buf_.insert(buf_.end(), iq.begin(), iq.end());
    while (int(buf_.size()) >= kSize) {
        const std::vector<double> p = kr::dsp::powerSpectrum(buf_.data(), window_);
        buf_.erase(buf_.begin(), buf_.begin() + kSize / 2);
        const double binHz = double(rate_) / kSize;
        double inBand = 0.0, total = 0.0;
        std::vector<double> filterBins;
        std::vector<double> usable;       // inside ±5 kHz, away from the Kiwi's filter edges
        for (int i = 0; i < kSize; ++i) {
            const double f = (i - kSize / 2) * binHz;
            total += p[size_t(i)];
            if (f >= lo_ && f <= hi_) { inBand += p[size_t(i)]; filterBins.push_back(p[size_t(i)]); }
            if (std::abs(f) < 5000.0) usable.push_back(p[size_t(i)]);
        }
        if (filterBins.empty() || usable.empty()) continue;
        ++frames_;
        // Some Kiwis pass only part of the band. If the receive filter sits in
        // the empty part, this Kiwi cannot hear the user at all.
        const double floor = percentile(filterBins, 0.2);
        const double occupied = percentile(usable, 0.75);
        if (10.0 * std::log10(std::max(occupied, 1e-30) / std::max(floor, 1e-30)) > 25.0) {
            ++uncovered_;
            continue;
        }
        // Signal and noise are both taken inside the filter, so the shape of
        // the Kiwi's passband cannot inflate the score.
        const double signal = peak_ ? *std::max_element(filterBins.begin(), filterBins.end())
                                    : inBand / double(filterBins.size());
        snr_.push_back(10.0 * std::log10(std::max(signal, 1e-30) / std::max(floor, 1e-30)));
        const double offset = rssiDbm - 10.0 * std::log10(std::max(total, 1e-30));
        noise_.push_back(10.0 * std::log10(std::max(floor, 1e-30)) + offset);
    }
}

double Scorer::scoreDb() const { return percentile(snr_, 0.9); }
double Scorer::noiseDbm() const { return percentile(noise_, 0.5); }

QString txModeName(TxMode m) {
    switch (m) {
    case TxMode::Listen: return QStringLiteral("listen");
    case TxMode::Manual: return QStringLiteral("manual");
    case TxMode::Tune: return QStringLiteral("tune");
    }
    return QStringLiteral("listen");
}

TxMode txModeFromName(const QString &name) {
    if (name == u"manual") return TxMode::Manual;
    if (name == u"tune") return TxMode::Tune;
    return TxMode::Listen;
}

QString Audition::phaseName(Phase p) {
    switch (p) {
    case Phase::Idle: return QStringLiteral("idle");
    case Phase::Listening: return QStringLiteral("listening");
    case Phase::Connecting: return QStringLiteral("connecting");
    case Phase::Quiet: return QStringLiteral("quiet");
    case Phase::WaitKey: return QStringLiteral("waitKey");
    case Phase::Keyed: return QStringLiteral("keyed");
    case Phase::Unkey: return QStringLiteral("unkey");
    case Phase::Tail: return QStringLiteral("tail");
    case Phase::Rest: return QStringLiteral("rest");
    }
    return {};
}

Audition::Audition(QString clientName, QObject *parent)
    : QObject(parent), clientName_(std::move(clientName)) {
    phaseTimer_.setSingleShot(true);
    connect(&phaseTimer_, &QTimer::timeout, this, &Audition::advance);
    restTimer_.setSingleShot(true);
    connect(&restTimer_, &QTimer::timeout, this, [this] {
        restDone_ = true;
        if (phase_ == Phase::Rest) advance();
    });
}

Audition::~Audition() {
    // The Rack drops the tune carrier itself when it goes; nothing is signalled from here.
    blockSignals(true);
    cancel();
}

void Audition::start(QList<kr::directory::Station> candidates, const kr::rack::Tuning &tuning,
                     QSet<QString> held, TxMode mode, int burstMs) {
    cancel();
    held_ = std::move(held);
    if (candidates.size() > kMaxTries) candidates = candidates.mid(0, kMaxTries);
    tuning_ = tuning;
    queue_ = std::move(candidates);
    partial_.clear();
    done_ = 0;
    total_ = int(std::min<qsizetype>(queue_.size(), kMaxCandidates));
    running_ = true;
    mode_ = mode;
    burstMs_ = std::clamp(burstMs, kMinBurstMs, kHardCeilingMs);
    txUsedMs_ = 0;
    lastKeyMs_ = 0;
    keyClock_.invalidate();
    firstBatch_ = true;
    qCInfo(lcAud) << "Audition of" << total_ << "Kiwis at" << qlonglong(tuning.centerHz) << "Hz,"
                  << txModeName(mode_);
    emit progress(done_, total_);
    if (mode_ == TxMode::Listen) {
        setPhase(Phase::Listening);
        launchMore();
    } else {
        launchBatch();
    }
}

void Audition::cancel() {
    const bool wasKeyed = keyClock_.isValid();
    const bool askedKey = mode_ == TxMode::Tune &&
                          (phase_ == Phase::WaitKey || phase_ == Phase::Keyed || phase_ == Phase::Unkey);
    if (wasKeyed) {
        txUsedMs_ += int(keyClock_.elapsed());
        lastKeyMs_ = int(keyClock_.elapsed());
        keyClock_.invalidate();
        // The radio still rests after a burst that was cut short.
        restDone_ = false;
        restTimer_.start(std::max(lastKeyMs_, burstMs_));
    }
    phaseTimer_.stop();
    for (auto &p : probes_) {
        p->deadline.stop();
        if (p->kiwi) {
            p->kiwi->disconnect(this);
            p->kiwi->close();
        }
    }
    probes_.clear();
    queue_.clear();
    running_ = false;
    const bool changed = phase_ != Phase::Idle;
    phase_ = Phase::Idle;
    phaseMs_ = -1;
    if (askedKey || wasKeyed) emit unkeyWanted();
    if (changed) emit phaseChanged();
}

int Audition::txUsedMs() const {
    return txUsedMs_ + (keyClock_.isValid() ? int(keyClock_.elapsed()) : 0);
}

int Audition::countdownMs() const {
    if (phaseMs_ < 0 || !phaseClock_.isValid()) return -1;
    return std::max<int>(0, phaseMs_ - int(phaseClock_.elapsed()));
}

int Audition::restRemainingMs() const {
    return restDone_ || !restTimer_.isActive() ? 0 : restTimer_.remainingTime();
}

void Audition::setPhase(Phase p, int ms) {
    const bool changed = phase_ != p;
    phase_ = p;
    phaseMs_ = ms;
    phaseClock_.start();
    phaseTimer_.stop();
    if (ms >= 0) phaseTimer_.start(ms);
    if (changed) emit phaseChanged();
}

void Audition::feedHeld(const QString &key, const kr::kiwi::SndFrame &frame, double sampleRate) {
    if (!running_) return;
    for (auto &p : probes_) {
        if (!p->held || p->station.key() != key) continue;
        if (!p->scorer) startProbeClock(p.get(), sampleRate);
        feed(p.get(), frame);
        return;
    }
}

void Audition::startProbeClock(Probe *p, double rate) {
    const int r = rate > 16000 ? 20250 : 12000;
    p->clock.start();
    p->streaming = true;
    if (mode_ == TxMode::Tune) {
        // A tune carrier may sit anywhere near the dial, even outside the receive
        // filter (some SDR programs key it on the carrier frequency itself), so the
        // strongest bin within 3 kHz either side counts, measured against the same
        // bins just before keying. A spur that was already there cancels out.
        p->scorer = std::make_unique<Scorer>(r, -kTuneSpanHz, kTuneSpanHz, true);
        p->quiet = std::make_unique<Scorer>(r, -kTuneSpanHz, kTuneSpanHz, true);
    } else {
        p->scorer = std::make_unique<Scorer>(r, tuning_.filterLowHz, tuning_.filterHighHz);
    }
    if (mode_ == TxMode::Listen) {
        p->deadline.start(settleMs_ + measureMs_);
    } else {
        // Bursts: the batch decides when it is done.
        p->busy = std::make_unique<Scorer>(r, tuning_.filterLowHz, tuning_.filterHighHz);
        p->deadline.stop();
    }
}

void Audition::feed(Probe *p, const kr::kiwi::SndFrame &f) {
    if (!p->scorer || p->clock.elapsed() < settleMs_) return;
    if (mode_ == TxMode::Listen) {
        p->scorer->feed(f.iq, f.rssiDbm);
        return;
    }
    switch (phase_) {
    case Phase::Keyed:
    case Phase::Unkey:
    case Phase::Tail:
        p->scorer->feed(f.iq, f.rssiDbm);
        break;
    case Phase::Connecting:
    case Phase::Quiet:
    case Phase::Rest:
    case Phase::WaitKey:
        if (p->quiet) p->quiet->feed(f.iq, f.rssiDbm);
        if (p->busy) p->busy->feed(f.iq, f.rssiDbm);
        break;
    default:
        break;
    }
}

Audition::Probe *Audition::makeProbe(const kr::directory::Station &station) {
    auto p = std::make_unique<Probe>();
    Probe *raw = p.get();
    raw->station = station;
    raw->deadline.setSingleShot(true);
    connect(&raw->deadline, &QTimer::timeout, this, [this, raw] { finishProbe(raw, {}); });
    // A Kiwi that has not started sending within 6 s is given up.
    raw->deadline.start(6000);
    if (held_.contains(raw->station.key())) {
        // Scored from the rack's own connection: the scorer starts on its first frame.
        raw->held = true;
        probes_.push_back(std::move(p));
        return raw;
    }
    raw->kiwi = std::make_unique<kr::kiwi::KiwiClient>(raw->station.host, raw->station.port, clientName_);
    raw->kiwi->tune(tuning_.centerHz);
    connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::sampleRateKnown, this,
            [this, raw](double rate) { startProbeClock(raw, rate); });
    connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::iqReceived, this,
            [this, raw](const kr::kiwi::SndFrame &f) { feed(raw, f); });
    connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::ended, this,
            [this, raw](kr::kiwi::EndReason reason, const QString &) {
        raw->timedUserOut = kr::kiwi::isTimeout(reason);
        QMetaObject::invokeMethod(this, [this, raw, reason] {
            finishProbe(raw, kr::kiwi::toString(reason));
        }, Qt::QueuedConnection);
    });
    raw->kiwi->open();
    probes_.push_back(std::move(p));
    return raw;
}

void Audition::launchMore() {
    int scored = 0;
    for (const Result &r : partial_) scored += r.measured ? 1 : 0;
    // Failures are replaced by the next stations, until enough are scored.
    if (scored + int(probes_.size()) >= kMaxCandidates) queue_.clear();
    while (running_ && int(probes_.size()) < kMaxParallel && !queue_.isEmpty())
        makeProbe(queue_.takeFirst());
    if (running_ && probes_.empty() && queue_.isEmpty()) publish();
}

// ---- Bursts (Manual and Tune) ----

void Audition::launchBatch() {
    if (!running_) return;
    int scored = 0;
    for (const Result &r : partial_) scored += r.measured ? 1 : 0;
    if (scored >= kMaxCandidates) queue_.clear();
    if (queue_.isEmpty()) {
        publish();
        return;
    }
    // Never start a burst that would take the whole Audition past its transmit limit.
    if (txUsedMs_ + burstMs_ > kMaxTotalTxMs) {
        emit notice(QStringLiteral("Audition stopped at its limit of %1 seconds of transmitting")
                        .arg(kMaxTotalTxMs / 1000));
        queue_.clear();
        publish();
        return;
    }
    // The rack's own Kiwis are measured in the first burst, beside the new ones.
    if (firstBatch_) {
        for (int i = queue_.size() - 1; i >= 0; --i)
            if (held_.contains(queue_[i].key())) makeProbe(queue_.takeAt(i));
    }
    int fresh = 0;
    while (fresh < kMaxParallel && !queue_.isEmpty() && scored + fresh < kMaxCandidates) {
        makeProbe(queue_.takeFirst());
        ++fresh;
    }
    setPhase(Phase::Connecting, 100);
}

bool Audition::frequencyBusy() const {
    int counted = 0, busy = 0;
    for (const auto &p : probes_) {
        if (!p->busy || p->busy->frames() < 10) continue;
        ++counted;
        if (p->busy->scoreDb() >= kBusyDb) ++busy;
    }
    return counted > 0 && busy * 2 > counted;
}

void Audition::stopTx(const QString &why) {
    if (!why.isEmpty()) emit notice(why);
    stopEarly();
}

void Audition::advance() {
    if (!running_ || mode_ == TxMode::Listen) return;
    switch (phase_) {
    case Phase::Connecting: {
        if (probes_.empty()) {          // every Kiwi in this batch failed: try the next ones
            launchBatch();
            return;
        }
        const bool ready = std::all_of(probes_.begin(), probes_.end(), [this](const auto &p) {
            return p->streaming && p->clock.elapsed() >= settleMs_;
        });
        if (!ready) {
            setPhase(Phase::Connecting, 100);   // look again shortly; the 6 s deadline drops the slow ones
            return;
        }
        setPhase(Phase::Quiet, kQuietMs);
        return;
    }
    case Phase::Quiet:
    case Phase::Rest:
        if (phase_ == Phase::Quiet && mode_ == TxMode::Tune && frequencyBusy()) {
            stopTx(QStringLiteral("The frequency is busy, so TUNE Audition did not transmit"));
            return;
        }
        if (!restDone_) {
            setPhase(Phase::Rest, restRemainingMs());
            return;
        }
        setPhase(Phase::WaitKey, mode_ == TxMode::Tune ? kKeyWaitTuneMs : kKeyWaitManualMs);
        if (mode_ == TxMode::Tune) emit keyWanted(burstMs_);
        return;
    case Phase::WaitKey:
        stopTx(mode_ == TxMode::Tune
                   ? QStringLiteral("The radio did not start TUNE, so Audition stopped")
                   : QStringLiteral("No transmission in %1 seconds, so Audition stopped").arg(kKeyWaitManualMs / 1000));
        return;
    case Phase::Keyed:
        if (mode_ == TxMode::Tune) emit unkeyWanted();
        // Manual: tell the user to unkey; measuring carries on until they do.
        setPhase(Phase::Unkey, mode_ == TxMode::Tune ? 2000 : kHardCeilingMs - burstMs_);
        return;
    case Phase::Unkey:
        if (mode_ == TxMode::Tune) {
            // The radio has not reported TUNE off: ask again, and stop.
            stopTx(QStringLiteral("The radio did not report TUNE off; Nice Rack asked it to stop again"));
        } else {
            phaseMs_ = -1;               // past the ceiling: keep warning until unkey
            emit phaseChanged();
        }
        return;
    case Phase::Tail:
        endBurst();
        return;
    default:
        return;
    }
}

void Audition::setTransmitting(bool on) {
    if (!running_ || mode_ == TxMode::Listen) return;
    if (on && phase_ == Phase::WaitKey) {
        keyClock_.start();
        setPhase(Phase::Keyed, burstMs_);
    } else if (!on && keyClock_.isValid() && (phase_ == Phase::Keyed || phase_ == Phase::Unkey)) {
        lastKeyMs_ = int(keyClock_.elapsed());
        txUsedMs_ += lastKeyMs_;
        keyClock_.invalidate();
        restDone_ = false;
        restTimer_.start(std::max(lastKeyMs_, burstMs_));
        setPhase(Phase::Tail, kTailMs);
    }
}

void Audition::endBurst() {
    firstBatch_ = false;
    while (!probes_.empty()) finishProbe(probes_.front().get(), {});
    launchBatch();
}

int Audition::stopEarly() {
    if (!running_) return 0;
    int scored = 0;
    for (const Result &r : partial_) scored += r.measured ? 1 : 0;
    // Close the Kiwis still being listened to, without counting them, and drop any carrier.
    QList<Result> keep = partial_;
    cancel();
    partial_ = keep;
    running_ = true;
    publish();
    return scored;
}

void Audition::publish() {
    {
        running_ = false;
        if (phase_ != Phase::Idle) {
            phaseTimer_.stop();
            phase_ = Phase::Idle;
            phaseMs_ = -1;
            emit phaseChanged();
        }
        std::stable_sort(partial_.begin(), partial_.end(), [](const Result &a, const Result &b) {
            if (a.measured != b.measured) return a.measured;
            // Near ties (same whole dB) go to the better directory SNR.
            const double ra = std::round(a.scoreDb), rb = std::round(b.scoreDb);
            if (ra != rb) return ra > rb;
            return a.station.snrDb > b.station.snrDb;
        });
        results_ = partial_;
        qCInfo(lcAud) << "Audition finished:" << results_.size() << "results";
        emit finished(results_);
    }
}

void Audition::finishProbe(Probe *p, const QString &reason) {
    const auto it = std::find_if(probes_.begin(), probes_.end(),
                                 [p](const auto &q) { return q.get() == p; });
    if (it == probes_.end()) return;
    Result r;
    r.station = p->station;
    r.timedUserOut = p->timedUserOut;
    if (p->scorer && p->scorer->filterUncovered()) {
        r.reason = QStringLiteral("its passband does not cover the receive filter");
    } else if (p->scorer && p->scorer->frames() >= 10) {
        r.measured = true;
        r.scoreDb = p->scorer->scoreDb();
        r.noiseDbm = p->scorer->noiseDbm();
        // Tune: how far the carrier rose above what this Kiwi heard just before.
        if (p->quiet && p->quiet->frames() >= 10) r.scoreDb -= p->quiet->scoreDb();
    } else {
        r.reason = reason.isEmpty() ? QStringLiteral("no answer") : reason;
    }
    if (!r.measured) qCInfo(lcAud) << r.station.name << "not scored:" << r.reason;
    else qCInfo(lcAud) << r.station.name << r.scoreDb << "dB";
    partial_.append(r);
    p->deadline.stop();
    if (p->kiwi) {
        p->kiwi->disconnect(this);
        p->kiwi->close();             // release the channel at once
        // The client may still be signalling; delete it later.
        p->kiwi.release()->deleteLater();
    }
    probes_.erase(it);
    done_ = std::min(done_ + 1, total_);
    emit progress(done_, total_);
    if (mode_ == TxMode::Listen) launchMore();
    else if (phase_ == Phase::Connecting && probes_.empty()) advance();
}

}  // namespace kr::audition
