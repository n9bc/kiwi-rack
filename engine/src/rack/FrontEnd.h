// Nice Rack: one Front End's engine side: its Kiwi connection, Local DSP,
// Hearing measurement and Recording.
#pragma once

#include "dsp/Demodulator.h"
#include "hearing/HearingMeter.h"
#include "kiwi/KiwiClient.h"
#include "rack/MasterVfo.h"
#include "rack/RackConfig.h"

#include <QObject>
#include <QString>
#include <QTimer>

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

    void powerOn();
    void powerOff();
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
    std::optional<OverRecording> finishOver(double thresholdDb);
    bool recording() const { return recording_; }

signals:
    void statusChanged(kr::rack::FrontEnd::Status status, const QString &detail);
    void timedOut(const QString &host, int port, kr::kiwi::EndReason reason);

private:
    void onSampleRate(double rate);
    void onFrame(const kr::kiwi::SndFrame &frame);
    void onEnded(kr::kiwi::EndReason reason, const QString &detail);
    void applyTuning();
    void sendTune();
    void setStatus(Status s, const QString &detail = {});

    FavoriteConfig favorite_;
    QString clientName_;
    double assumedDelay_;
    std::unique_ptr<kr::kiwi::KiwiClient> kiwi_;
    std::unique_ptr<kr::dsp::Demodulator> demod_;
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
    bool savedCleanup_ = false;
    QTimer retry_;
    int firstRetryMs_ = 60 * 1000;
    int nextRetryMs_ = 60 * 1000;
    // Limits retunes while the VFO knob spins (HANDOFF Master VFO).
    QTimer tuneGap_;
};

}  // namespace kr::rack
