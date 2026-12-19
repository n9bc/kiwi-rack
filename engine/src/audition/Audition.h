// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: Audition mode (ADR 0012). Listens to many Kiwis briefly, a few at
// a time, on the Master VFO, and ranks them by measured signal.
#pragma once

#include "directory/StationDirectory.h"
#include "kiwi/KiwiClient.h"
#include "rack/MasterVfo.h"

#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QObject>
#include <QTimer>

#include <memory>
#include <vector>

namespace kr::audition {

struct Result {
    kr::directory::Station station;
    bool measured = false;     // false: could not listen (full, password, down)
    double scoreDb = -99.0;    // signal in the filter over the noise in the passband
    double noiseDbm = 0.0;
    QString reason;
    bool timedUserOut = false; // inactivity / IP time limit / kicked: never connect again
};

// Scores one listening session from FFT power spectra: the 90th percentile,
// over frames, of the in-filter power above the median bin of the passband.
class Scorer {
public:
    Scorer(int sampleRate, double filterLowHz, double filterHighHz);
    void feed(const std::vector<std::complex<float>> &iq, double rssiDbm);
    int frames() const { return int(snr_.size()); }
    // True when most frames show the receive filter outside the Kiwi's passband.
    bool filterUncovered() const { return frames_ > 0 && uncovered_ * 2 > frames_; }
    double scoreDb() const;
    double noiseDbm() const;

private:
    int rate_;
    double lo_, hi_;
    std::vector<double> window_;
    std::vector<std::complex<float>> buf_;
    std::vector<double> snr_;
    std::vector<double> noise_;
    int frames_ = 0;
    int uncovered_ = 0;
};

class Audition : public QObject {
    Q_OBJECT
public:
    explicit Audition(QString clientName, QObject *parent = nullptr);
    ~Audition() override;

    static constexpr int kMaxParallel = 8;
    static constexpr int kMaxCandidates = 50;   // scored stations wanted
    static constexpr int kMaxTries = 80;        // stations tried at most, to replace failures

    // Settling and measuring time per candidate (0.5 s + 3 s).
    void setTimes(int settleMs, int measureMs) { settleMs_ = settleMs; measureMs_ = measureMs; }

    // held: keys ("host:port", lower case) of candidates the rack is already
    // receiving. They are scored from that stream (feedHeld) instead of a
    // second connection, which a Kiwi with no free seat would refuse.
    void start(QList<kr::directory::Station> candidates, const kr::rack::Tuning &tuning,
               QSet<QString> held = {});
    // A frame from the rack's own connection to the station with this key.
    void feedHeld(const QString &key, const kr::kiwi::SndFrame &frame, double sampleRate);
    void cancel();
    // Stops now and keeps what was scored so far, as if it had finished.
    // Returns how many stations were scored.
    int stopEarly();
    bool running() const { return running_; }
    // Used for the next candidates it connects to.
    void setClientName(const QString &name) { clientName_ = name; }
    int done() const { return done_; }
    int total() const { return total_; }
    double frequencyHz() const { return tuning_.centerHz; }
    // The latest ranking, best first.
    const QList<Result> &results() const { return results_; }
    // Restores a saved ranking (from before a restart).
    void restore(QList<Result> results, double frequencyHz) {
        results_ = std::move(results);
        tuning_.centerHz = frequencyHz;
    }

signals:
    void progress(int done, int total);
    void finished(const QList<kr::audition::Result> &results);

private:
    struct Probe {
        kr::directory::Station station;
        std::unique_ptr<kr::kiwi::KiwiClient> kiwi;
        std::unique_ptr<Scorer> scorer;
        QElapsedTimer clock;
        QTimer deadline;
        bool streaming = false;
        bool timedUserOut = false;
        bool held = false;        // scored from the rack's own stream; no kiwi
    };
    void launchMore();
    void finishProbe(Probe *p, const QString &reason);
    void publish();

    QString clientName_;
    int settleMs_ = 500;
    int measureMs_ = 3000;
    bool running_ = false;
    kr::rack::Tuning tuning_;
    QList<kr::directory::Station> queue_;
    QSet<QString> held_;
    std::vector<std::unique_ptr<Probe>> probes_;
    QList<Result> partial_;
    QList<Result> results_;
    int done_ = 0;
    int total_ = 0;
};

}  // namespace kr::audition
