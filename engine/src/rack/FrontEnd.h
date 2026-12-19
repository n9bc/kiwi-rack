// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: one Front End's engine side: its Kiwi connection, Local DSP,
// Hearing measurement and Recording.
#pragma once

#include "dsp/Demodulator.h"
#include "dsp/Resampler.h"
#include "hearing/HearingMeter.h"
#include "kiwi/KiwiClient.h"
#include "rack/MasterVfo.h"
#include "rack/RackConfig.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>

#include <deque>
#include <memory>
#include <vector>

namespace kr::rack {

// Seconds on a steady clock shared by every Front End.
double steadySeconds();

// The Kiwi's delay from a packet's GPS time-of-week stamp, or a negative value
// when it cannot be worked out.
double delayFromGps(quint32 gpsSeconds, quint32 gpsNanoseconds, double packetSeconds,
                    const QDateTime &arrivalUtc);

struct OverRecording {
    QString frontEndName;
    QString host;
    int port = 0;
    std::vector<float> audio;        // mono, Demodulator::kOutputRate
    kr::hearing::Result hearing;
    double kiwiFrequencyHz = 0.0;
    double offsetHz = 0.0;
    double delaySeconds = 0.0;
    bool delayMeasured = false;
    int manualGain = 0;
    Tuning tuning;
    bool dropped = false;            // the Kiwi connection ended during the Over
    bool adcOverflow = false;        // the Kiwi's ADC overloaded during the Over
    bool noiseBlanker = false;       // the Kiwi's own noise blanker was on
};

class FrontEnd : public QObject {
    Q_OBJECT
public:
    enum class Status {
        Off,                 // Powered Off
        Connecting,
        Receiving,
        OutOfCoverage,       // the Kiwi cannot receive the Master VFO
        Unavailable,         // full, needs a password, down or timed us out
    };
    Q_ENUM(Status)

    FrontEnd(FavoriteConfig favorite, QString clientName, double assumedDelaySeconds,
             QObject *parent = nullptr);
    ~FrontEnd() override;

    const FavoriteConfig &favorite() const { return favorite_; }
    Status status() const { return status_; }
    QString statusDetail() const { return detail_; }
    double delaySeconds() const;
    bool delayMeasured() const { return !delays_.empty(); }

    // Connects once the Master VFO is known; until then the Front End waits,
    // so it never holds a Kiwi Channel without a frequency to tune it to.
    void powerOn();
    bool poweredOn() const { return wantOn_ || kiwi_ != nullptr; }
    void powerOff();
    // Moves this Front End to another Remote Receiver, reconnecting if it was on.
    void setStation(const FavoriteConfig &station);
    // Pinned or Auto, with no reconnect.
    void setAutoPick(bool on) { favorite_.autoPick = on; }
    void setTuning(const Tuning &tuning);
    // How long to wait before trying a full, offline or dropped Favorite again.
    // Stations that timed us out or need a password are never retried.
    // The first wait is 1 minute and doubles after each failure, up to 15.
    void setRetrySeconds(double seconds) { firstRetryMs_ = nextRetryMs_ = int(seconds * 1000); }
    // The wait before the next retry, for tests.
    int nextRetryMs() const { return nextRetryMs_; }

    // Recording an Over (ADR 0005, 0007). Times are steadySeconds().
    void startOver(double keyUpSeconds);
    void endOver(double keyDownSeconds);
    // Stops capturing after the tail and returns the Recording; nothing when
    // this Front End did not record (off, unavailable, out of coverage).
    // The Recording is cut to unkey + tailSeconds, however long the Rack waited
    // for the Hearing test's after-unkey check.
    std::optional<OverRecording> finishOver(double thresholdDb, double tailSeconds = 2.0);
    bool recording() const { return recording_; }

    // For the Front End screens (ADR 0010).
    double kiwiFrequencyHz() const { return kiwiCenterHz_; }
    double sMeterDbm() const { return sMeterDbm_; }
    int manualGain() const { return favorite_.manualGain; }
    void setManualGain(int gain);

    // How this Front End is listened to: noise keys, listening filter, AGC,
    // squelch, RIT and automatic RF gain. Put back to the Master VFO's
    // settings while recording an Over (ADR 0007).
    const ListenConfig &listen() const { return favorite_.listen; }
    void setListen(const ListenConfig &listen);
    // The filter heard now, relative to the Kiwi's centre.
    std::pair<double, double> listeningFilter() const;

    // The Kiwi's ADC overloaded, or our own I/Q clipped, in the last 2 seconds.
    bool overloaded() const;
    bool adcOverflow() const { return steadySeconds() < adcOverflowUntil_; }
    // Seconds until the Kiwi's time limit ends this channel; -1 when it has none.
    int timeLeftSeconds() const;
    // 1 inactivity limit, 2 24 hour per-IP limit, 0 none.
    int timeLimitType() const { return timeLeftSeconds() >= 0 ? timeLimitType_ : 0; }
    // Used from the next connection to the Kiwi; a live connection keeps the old name.
    // Until a real callsign is set the Front End waits instead of connecting.
    void setClientName(const QString &name);

signals:
    void statusChanged(kr::rack::FrontEnd::Status status, const QString &detail);
    void timedOut(const QString &host, int port, kr::kiwi::EndReason reason);
    // About 23 spectra a second across the Kiwi's I/Q passband, in dBm per
    // bin (lowest frequency first), centred on centerHz.
    void spectrum(const QVector<float> &dbm, double centerHz, double spanHz);
    // Demodulated audio, mono, Demodulator::kOutputRate.
    void audio(const QVector<float> &samples);
    // Every I/Q frame as the Kiwi sent it, at the Kiwi's own sample rate.
    void iqFrame(const kr::kiwi::SndFrame &frame, double sampleRate);

private:
    void onSampleRate(double rate);
    void onFrame(const kr::kiwi::SndFrame &frame);
    void onEnded(kr::kiwi::EndReason reason, const QString &detail);
    void applyTuning();
    void sendTune();
    void feedSpectrum(const kr::kiwi::SndFrame &frame);
    void setStatus(Status s, const QString &detail = {});
    void applyListening();
    void autoGain(const kr::kiwi::SndFrame &frame, double now);

    FavoriteConfig favorite_;
    QString clientName_;
    double assumedDelay_;
    std::unique_ptr<kr::kiwi::KiwiClient> kiwi_;
    std::unique_ptr<kr::dsp::Demodulator> demod_;
    std::unique_ptr<kr::dsp::IqResampler> resampler_;
    int kiwiRate_ = 12000;
    std::unique_ptr<kr::hearing::HearingMeter> meter_;
    Status status_ = Status::Off;
    QString detail_;

    Tuning tuning_;
    bool haveTuning_ = false;
    double kiwiCenterHz_ = 0.0;
    double offsetHz_ = 0.0;
    std::deque<double> delays_;

    bool recording_ = false;
    bool dropped_ = false;
    double keyUp_ = 0.0;
    double keyDown_ = 0.0;
    std::vector<float> audio_;
    bool overAdcOverflow_ = false;
    double adcOverflowUntil_ = 0.0;
    double clippedUntil_ = 0.0;
    // Automatic RF gain: the loudest sample since the last change, and when that was.
    float autoPeak_ = 0.0f;
    double autoSince_ = 0.0;
    int timeLeft_ = -1;
    int timeLimitType_ = 0;
    double timeLeftAt_ = 0.0;
    QTimer retry_;
    int firstRetryMs_ = 60 * 1000;
    int nextRetryMs_ = 60 * 1000;
    // Limits retunes while the VFO knob spins (HANDOFF Master VFO).
    QTimer tuneGap_;
    bool wantOn_ = false;
    double sMeterDbm_ = -127.0;
    std::vector<std::complex<float>> fftIn_;
    std::vector<double> window_;
};

}  // namespace kr::rack
