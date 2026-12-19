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

Scorer::Scorer(int sampleRate, double filterLowHz, double filterHighHz)
    : rate_(sampleRate), lo_(filterLowHz), hi_(filterHighHz),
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
        const double signal = inBand / double(filterBins.size());
        snr_.push_back(10.0 * std::log10(std::max(signal, 1e-30) / std::max(floor, 1e-30)));
        const double offset = rssiDbm - 10.0 * std::log10(std::max(total, 1e-30));
        noise_.push_back(10.0 * std::log10(std::max(floor, 1e-30)) + offset);
    }
}

double Scorer::scoreDb() const { return percentile(snr_, 0.9); }
double Scorer::noiseDbm() const { return percentile(noise_, 0.5); }

Audition::Audition(QString clientName, QObject *parent)
    : QObject(parent), clientName_(std::move(clientName)) {}

Audition::~Audition() { cancel(); }

void Audition::start(QList<kr::directory::Station> candidates, const kr::rack::Tuning &tuning,
                     QSet<QString> held) {
    cancel();
    held_ = std::move(held);
    if (candidates.size() > kMaxTries) candidates = candidates.mid(0, kMaxTries);
    tuning_ = tuning;
    queue_ = std::move(candidates);
    partial_.clear();
    done_ = 0;
    total_ = int(std::min<qsizetype>(queue_.size(), kMaxCandidates));
    running_ = true;
    qCInfo(lcAud) << "Audition of" << total_ << "Kiwis at" << qlonglong(tuning.centerHz) << "Hz";
    emit progress(done_, total_);
    launchMore();
}

void Audition::cancel() {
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
}

void Audition::feedHeld(const QString &key, const kr::kiwi::SndFrame &frame, double sampleRate) {
    if (!running_) return;
    for (auto &p : probes_) {
        if (!p->held || p->station.key() != key) continue;
        if (!p->scorer) {
            p->scorer = std::make_unique<Scorer>(sampleRate > 16000 ? 20250 : 12000,
                                                 tuning_.filterLowHz, tuning_.filterHighHz);
            p->clock.start();
            p->streaming = true;
            p->deadline.start(settleMs_ + measureMs_);
        }
        if (p->clock.elapsed() >= settleMs_) p->scorer->feed(frame.iq, frame.rssiDbm);
        return;
    }
}

void Audition::launchMore() {
    int scored = 0;
    for (const Result &r : partial_) scored += r.measured ? 1 : 0;
    // Failures are replaced by the next stations, until enough are scored.
    if (scored + int(probes_.size()) >= kMaxCandidates) queue_.clear();
    while (running_ && int(probes_.size()) < kMaxParallel && !queue_.isEmpty()) {
        auto p = std::make_unique<Probe>();
        Probe *raw = p.get();
        raw->station = queue_.takeFirst();
        if (held_.contains(raw->station.key())) {
            // Scored from the rack's own connection: the scorer starts on its first frame.
            raw->held = true;
            raw->deadline.setSingleShot(true);
            connect(&raw->deadline, &QTimer::timeout, this, [this, raw] { finishProbe(raw, {}); });
            raw->deadline.start(6000);
            probes_.push_back(std::move(p));
            continue;
        }
        raw->kiwi = std::make_unique<kr::kiwi::KiwiClient>(raw->station.host, raw->station.port, clientName_);
        raw->kiwi->tune(tuning_.centerHz);
        connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::sampleRateKnown, this, [this, raw](double rate) {
            raw->scorer = std::make_unique<Scorer>(rate > 16000 ? 20250 : 12000,
                                                   tuning_.filterLowHz, tuning_.filterHighHz);
            raw->clock.start();
            raw->streaming = true;
            raw->deadline.start(settleMs_ + measureMs_);
        });
        connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::iqReceived, this,
                [this, raw](const kr::kiwi::SndFrame &f) {
            if (raw->scorer && raw->clock.elapsed() >= settleMs_) raw->scorer->feed(f.iq, f.rssiDbm);
        });
        connect(raw->kiwi.get(), &kr::kiwi::KiwiClient::ended, this,
                [this, raw](kr::kiwi::EndReason reason, const QString &) {
            raw->timedUserOut = kr::kiwi::isTimeout(reason);
            QMetaObject::invokeMethod(this, [this, raw, reason] {
                finishProbe(raw, kr::kiwi::toString(reason));
            }, Qt::QueuedConnection);
        });
        raw->deadline.setSingleShot(true);
        connect(&raw->deadline, &QTimer::timeout, this, [this, raw] { finishProbe(raw, {}); });
        // A Kiwi that has not started sending within 6 s is given up.
        raw->deadline.start(6000);
        raw->kiwi->open();
        probes_.push_back(std::move(p));
    }
    if (running_ && probes_.empty() && queue_.isEmpty()) publish();
}

int Audition::stopEarly() {
    if (!running_) return 0;
    int scored = 0;
    for (const Result &r : partial_) scored += r.measured ? 1 : 0;
    // Close the Kiwis still being listened to, without counting them.
    for (auto &p : probes_) {
        p->deadline.stop();
        if (p->kiwi) {
            p->kiwi->disconnect(this);
            p->kiwi->close();
        }
    }
    probes_.clear();
    queue_.clear();
    publish();
    return scored;
}

void Audition::publish() {
    {
        running_ = false;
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
    launchMore();
}

}  // namespace kr::audition
