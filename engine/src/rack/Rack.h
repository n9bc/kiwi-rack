// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the Rack: up to six Front Ends following the Master VFO, and the
// Armed / Over / Recording cycle (HANDOFF Recording, ADR 0005, 0006).
#pragma once

#include "audition/Audition.h"
#include "directory/StationDirectory.h"
#include "rack/FrontEnd.h"
#include "rack/MasterVfo.h"
#include "rack/RackConfig.h"
#include "radio/RadioLink.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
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
    // Asks the SDR program to tune its VFO A to `hz` (the frequency it shows), as a
    // face's main dial does. The Master VFO moves only when the SDR program reports
    // the new frequency back, so the radio stays the one source of truth (ADR 0013).
    // Refused while keyed, while the radio is away, or before its frequency is known.
    bool tuneRadio(double hz, QString *why = nullptr);

    // Station picker and Audition mode (ADR 0009, 0012).
    // Where changes to the Favorites are saved; empty: not saved.
    void setConfigPath(const QString &path) { configPath_ = path; }
    kr::directory::StationDirectory &directory() { return *directory_; }
    kr::audition::Audition &audition() { return audition_; }
    // Stations for Front End `index`'s picker, best first.
    QJsonArray stationList(int index) const;
    // Pins a Remote Receiver as Front End `index`'s Favorite.
    bool pin(int index, const QString &host, int port, const QString &name, QString *error);
    // Hands Front End `index` to Audition mode.
    void setAuto(int index);
    // Runs an Audition now on the Master VFO; false when it cannot. Only one the user
    // pressed (`pressed`) uses the chosen transmit mode; any other only listens.
    bool runAudition(QString *why = nullptr, bool pressed = false);
    // Stops a running Audition and drops what it had scored; a queued one (waiting for the Over to end) is dropped too.
    void stopAudition();
    // Stops any running Audition and starts a fresh one.
    bool restartAudition(QString *why = nullptr, bool pressed = false);
    // How a pressed AUDITION gets a signal: "listen", "manual" or "tune" (ADR 0014).
    // "tune" is refused until the user has confirmed it once (`confirmTune`). Saved.
    bool setAuditionTx(const QString &mode, bool confirmTune, QString *why = nullptr);
    void setAuditionBurstSeconds(int seconds);
    void setTuneDrivePercent(int percent);
    // Nice Rack has the radio's tune carrier keyed right now.
    bool tuneKeyedByRack() const { return tuneOwned_; }
    QList<kr::directory::Station> auditionCandidates() const;
    // Where Audition looks: "us" (default), "au" or "world". Saved.
    QString auditionRegion() const { return config_.auditionRegion; }
    void setAuditionRegion(const QString &region);
    // The callsign every Kiwi owner sees. Saved; used from each Kiwi's next connection.
    QString clientName() const { return config_.clientName; }
    void setClientName(const QString &name);
    // False while the callsign is the placeholder: no Kiwi is connected then.
    bool callsignSet() const { return isCallsignSet(config_.clientName); }

    // Settings (saved to rack.json).
    const RackConfig &config() const { return config_; }
    // A Maidenhead locator; empty clears it. False when it is not a locator.
    bool setHomeGrid(const QString &grid);
    void setHearingThreshold(double db);
    // Reconnects to the SDR program at this address.
    bool setTciUrl(const QString &url);
    // Follows another kind of radio ("tci", "flex", "hamlib"), at `address` when one is
    // given (a ws:// URL for TCI, host[:port] for Flex and rigctld; empty Flex: find it).
    bool setRadio(const QString &kind, const QString &address, QString *why = nullptr);
    bool setRadioAddress(kr::radio::Kind kind, const QString &address, QString *why = nullptr);
    // The radio can key a tune carrier for TUNE Audition (TCI and Flex can; Hamlib cannot).
    bool radioCanTune() const { return config_.radio != kr::radio::Kind::Hamlib; }
    // What the Rack is following, such as "FLEX-6600 at 192.168.1.20".
    QString radioDescription() const;
    // Area Audition: centre grid (empty: home), radius and spread in miles (0: none).
    bool setAuditionArea(const QString &grid, double radiusMiles, double spreadMiles);

    // How Front End `index` is listened to (noise keys, filter, AGC, squelch, RIT, auto RF gain).
    void setListen(int index, const ListenConfig &listen);
    // The radio is transmitting or tuning (lamps on the faces).
    bool transmitting() const { return vfo_.transmitting(); }
    bool tuneOn() const { return vfo_.tuneOn(); }

signals:
    void armedChanged(bool armed);
    void overStarted();
    void overSaved(const kr::rack::OverSummary &summary);
    void radioConnectedChanged(bool connected);
    void settingsChanged();
    void stationsChanged();
    // Something the user should be told (a transmitting Audition stopped, and why).
    void notice(const QString &text);

private:
    void onOverStarted();
    void onOverEnded();
    void finishOver();
    void assignAutoFrontEnds();
    void saveConfig();
    void openRadio();
    void reopenRadio();
    QSet<QString> heldKeys(int except) const;

    RackConfig config_;
    QString root_;
    MasterVfo vfo_;
    std::unique_ptr<kr::radio::RadioLink> radio_;
    std::vector<std::unique_ptr<FrontEnd>> frontEnds_;
    QSet<QString> timedOut_;        // host:port of Stations that timed us out
    bool armed_ = false;
    bool radioConnected_ = false;
    bool muteOnTx_ = false;
    int solo_ = 0;
    OverSummary lastOver_;
    QString configPath_;
    std::unique_ptr<kr::directory::StationDirectory> directory_;
    kr::audition::Audition audition_;
    bool auditionAfterOver_ = false;
    bool assignPending_ = false;
    QHash<int, QDateTime> lastAuditionByBand_;   // band (MHz) -> when
    // Stations that turned an Auto Front End away; skipped for 6 hours.
    QHash<QString, QDateTime> refused_;
    bool refusedRecently(const QString &key) const;
    // Timeouts, refusals and the last Audition survive a restart, so a restart
    // neither reconnects to a Station that timed the user out nor re-runs an
    // Audition that is still fresh.
    QString statePath() const;
    void saveState() const;
    void loadState();
    QTimer bandWatch_;
    int lastBand_ = -1;
    QDateTime lastAuditionStart_;
    bool overActive_ = false;
    bool tailPending_ = false;
    QDateTime keyUpUtc_;
    double overFrequencyHz_ = 0.0;
    QTimer tail_;
    QTimer purge_;
    // tuneRadio: the first frequency goes out at once; while the dial keeps
    // spinning, the latest goes out at most every kRadioTuneGapMs, and the last
    // is never dropped.
    void sendRadioTune();
    // TUNE Audition: the only place Nice Rack keys the radio.
    void keyTune(int ms);
    void unkeyTune();
    void updateAuditionTx();
    bool tuneOwned_ = false;
    bool unkeyOnReconnect_ = false;
    int driveBeforeTune_ = -1;
    QTimer tuneCeiling_;
    QTimer radioTuneGap_;
    double radioTunePendingHz_ = 0.0;
};

}  // namespace kr::rack
