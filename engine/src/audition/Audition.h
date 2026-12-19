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
// With `peak`, the signal is the strongest bin in the filter instead of the
// mean: a tune carrier fills one bin, and a mean over the filter would bury it.
class Scorer {
public:
    Scorer(int sampleRate, double filterLowHz, double filterHighHz, bool peak = false);
    void feed(const std::vector<std::complex<float>> &iq, double rssiDbm);
    int frames() const { return int(snr_.size()); }
    // True when most frames show the receive filter outside the Kiwi's passband.
    bool filterUncovered() const { return frames_ > 0 && uncovered_ * 2 > frames_; }
    double scoreDb() const;
    double noiseDbm() const;

private:
    int rate_;
    double lo_, hi_;
    bool peak_ = false;
    std::vector<double> window_;
    std::vector<std::complex<float>> buf_;
    std::vector<double> snr_;
    std::vector<double> noise_;
    int frames_ = 0;
    int uncovered_ = 0;
};

// How an Audition gets a signal to compare (ADR 0014).
//  - Listen: whatever is on the frequency already (ADR 0012). Never transmits.
//  - Manual: the user keys and talks when told to; Nice Rack never keys the radio.
//  - Tune: Nice Rack keys a low-drive tune carrier through the SDR program.
// Manual and Tune run in bursts: a batch of Kiwis connects and listens quietly,
// the radio transmits for one burst while every Kiwi in the batch measures it,
// then the radio rests while the next batch connects.
enum class TxMode { Listen, Manual, Tune };
QString txModeName(TxMode m);                  // "listen", "manual", "tune"
TxMode txModeFromName(const QString &name);    // anything unknown: Listen

class Audition : public QObject {
    Q_OBJECT
public:
    explicit Audition(QString clientName, QObject *parent = nullptr);
    ~Audition() override;

    static constexpr int kMaxParallel = 8;
    static constexpr int kMaxCandidates = 50;   // scored stations wanted
    static constexpr int kMaxTries = 80;        // stations tried at most, to replace failures

    // Transmitting Auditions (Manual and Tune). These limits cannot be changed in Settings.
    static constexpr int kDefaultBurstMs = 5000;
    static constexpr int kMinBurstMs = 2000;
    static constexpr int kHardCeilingMs = 10000;   // one key-down never lasts longer (Tune)
    static constexpr int kMaxTotalTxMs = 60000;    // transmit time of one whole Audition
    static constexpr int kQuietMs = 2000;          // listened to before each burst (busy check)
    static constexpr int kTailMs = 1500;           // still measured after unkey (Kiwi delay)
    static constexpr int kKeyWaitTuneMs = 3000;    // the radio must report TUNE on by then
    static constexpr int kKeyWaitManualMs = 30000; // the user must key by then
    // A frequency is busy when most Kiwis already hear this much in the filter
    // before anything is sent (noise alone scores about 7 dB with this Scorer).
    static constexpr double kBusyDb = 13.0;
    static constexpr double kTuneSpanHz = 3000.0;

    enum class Phase { Idle, Listening, Connecting, Quiet, WaitKey, Keyed, Unkey, Tail, Rest };
    static QString phaseName(Phase p);

    // Settling and measuring time per candidate (0.5 s + 3 s).
    void setTimes(int settleMs, int measureMs) { settleMs_ = settleMs; measureMs_ = measureMs; }

    // held: keys ("host:port", lower case) of candidates the rack is already
    // receiving. They are scored from that stream (feedHeld) instead of a
    // second connection, which a Kiwi with no free seat would refuse.
    void start(QList<kr::directory::Station> candidates, const kr::rack::Tuning &tuning,
               QSet<QString> held = {}, TxMode mode = TxMode::Listen, int burstMs = kDefaultBurstMs);
    // The radio's transmit state as the SDR program reports it (trx or tune).
    void setTransmitting(bool on);
    TxMode mode() const { return mode_; }
    Phase phase() const { return phase_; }
    int burstMs() const { return burstMs_; }
    // Milliseconds transmitted in this Audition so far (or in the last one).
    int txUsedMs() const;
    // Milliseconds left in the current phase (burst countdown, rest, wait for key); -1: none.
    int countdownMs() const;
    // Manual: the user is still keyed past the hard ceiling.
    // Milliseconds the radio must still rest after the last burst; 0: ready.
    int restRemainingMs() const;
    bool overrun() const { return phase_ == Phase::Unkey && keyClock_.isValid() && keyClock_.elapsed() >= kHardCeilingMs; }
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
    // Tune: key the radio's tune carrier for at most `ms` / drop it now.
    void keyWanted(int ms);
    void unkeyWanted();
    // Something the user should know (frequency busy, radio did not key, ...).
    void notice(const QString &text);
    void phaseChanged();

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
        std::unique_ptr<Scorer> quiet;   // bursts: the same measure before the radio transmits
        std::unique_ptr<Scorer> busy;    // bursts: what is on the frequency already (busy check)
    };
    void launchMore();
    Probe *makeProbe(const kr::directory::Station &station);
    // Bursts (Manual and Tune).
    void feed(Probe *p, const kr::kiwi::SndFrame &f);
    void startProbeClock(Probe *p, double rate);
    void launchBatch();
    void advance();
    void setPhase(Phase p, int ms = -1);
    void endBurst();
    bool frequencyBusy() const;
    void stopTx(const QString &why);
    QTimer phaseTimer_;
    QElapsedTimer phaseClock_;
    int phaseMs_ = -1;
    QElapsedTimer keyClock_;
    int txUsedMs_ = 0;
    int lastKeyMs_ = 0;
    bool restDone_ = true;
    QTimer restTimer_;
    TxMode mode_ = TxMode::Listen;
    Phase phase_ = Phase::Idle;
    int burstMs_ = kDefaultBurstMs;
    bool firstBatch_ = true;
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
