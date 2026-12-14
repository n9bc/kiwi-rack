// Nice Rack: the Rack: up to six Front Ends following the Master VFO, and the
// Armed / Over / Recording cycle (HANDOFF Recording, ADR 0005, 0006).
#pragma once

#include "rack/FrontEnd.h"
#include "rack/MasterVfo.h"
#include "rack/RackConfig.h"
#include "tci/TciClient.h"

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <memory>
#include <vector>

namespace kr::rack {

struct OverSummary {
    QString folder;                 // the Over's folder
    QStringList heard;              // WAV files kept
    QStringList notHeard;           // WAV files moved to "Not heard"
};

class Rack : public QObject {
    Q_OBJECT
public:
    explicit Rack(RackConfig config, QObject *parent = nullptr);
    ~Rack() override;

    void start();
    void setArmed(bool armed);
    bool armed() const { return armed_; }
    QString recordingsRoot() const { return root_; }
    const std::vector<std::unique_ptr<FrontEnd>> &frontEnds() const { return frontEnds_; }
    MasterVfo &masterVfo() { return vfo_; }
    bool radioConnected() const { return radioConnected_; }
    bool keyed() const { return vfo_.keyed(); }
    // Mute on TX: silence Front End audio while transmitting (recording carries on).
    bool muteOnTx() const { return muteOnTx_; }
    void setMuteOnTx(bool on);
    // The Front End heard live (Solo); -1 for none.
    int solo() const { return solo_; }
    void setSolo(int index);
    const OverSummary &lastOver() const { return lastOver_; }

signals:
    void armedChanged(bool armed);
    void overStarted();
    void overSaved(const kr::rack::OverSummary &summary);
    void radioConnectedChanged(bool connected);
    void settingsChanged();

private:
    void onOverStarted();
    void onOverEnded();
    void finishOver();

    RackConfig config_;
    QString root_;
    MasterVfo vfo_;
    std::unique_ptr<kr::tci::TciClient> tci_;
    std::vector<std::unique_ptr<FrontEnd>> frontEnds_;
    QSet<QString> timedOut_;        // host:port of Stations that timed us out
    bool armed_ = false;
    bool radioConnected_ = false;
    bool muteOnTx_ = false;
    int solo_ = 0;
    OverSummary lastOver_;
    bool overActive_ = false;
    bool tailPending_ = false;
    QDateTime keyUpUtc_;
    double overFrequencyHz_ = 0.0;
    QTimer tail_;
    QTimer purge_;
};

}  // namespace kr::rack
