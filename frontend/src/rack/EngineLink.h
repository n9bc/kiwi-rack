// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#pragma once

// The connection to the Nice Rack engine (docs/front-end-protocol.md): its state, the Kiwis'
// spectra and the Solo radio's audio. Reconnects every 2 seconds on its own.

#include <QHash>
#include <algorithm>
#include <cmath>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <QWebSocket>
#include <optional>

namespace rack {

/// How one radio is listened to (the engine's ListenConfig).
struct ListenState {
    int nr = 0;
    bool notch = false, nb = false, snb = false, apf = false;
    int widthHz = 0, shiftHz = 0, agc = 3, squelch = 0, ritHz = 0;
    bool rit = false, autoRf = false;
    int agcTopDb = 80;
    bool manualNotch = false;
    int notchHz = 1000, notchWidthHz = 100, nbThreshold = 50, apfGainDb = 6;
};

struct FrontEndState {
    int index = 0;
    QString name, host, status, detail;
    int port = 0;
    bool poweredOn = false;
    std::optional<double> sMeterDbm;
    double gain = 0;
    bool recording = false;
    bool autoPick = false;
    ListenState listen;
    double listenLowHz = 0, listenHighHz = 0;
    bool overloaded = false, adcOverflow = false;
    /// Seconds before the Kiwi's time limit ends this channel; -1: no limit.
    int timeLeftSeconds = -1;
    int timeLimit = 0;
};

/// The settings in rack.json that the Settings window changes.
struct SettingsState {
    QString tci, homeGrid, auditionGrid;
    bool hasHome = false;
    double hearingThresholdDb = 15, auditionRadiusMiles = 0, auditionSpreadMiles = 0;
    /// How a pressed AUDITION gets a signal: "listen", "manual" or "tune".
    QString auditionTx = "listen";
    int auditionBurstSeconds = 5, tuneDrivePercent = 10;
    bool tuneConfirmed = false;
    /// The radio Nice Rack follows: "tci", "flex" or "hamlib", and where (ADR 0015).
    QString radio = "tci", flexAddress, hamlibAddress = "127.0.0.1:4532", radioDescription;
    bool radioCanTune = true;
};

struct VfoState {
    double displayHz = 0, centerHz = 0;
    QString mode;
    bool supported = true;
    double filterLowHz = 0, filterHighHz = 0;
};

struct RackState {
    bool armed = false, muteOnTx = false;
    int solo = -1;
    bool radioConnected = false, keyed = false;
    /// The radio is transmitting (an Over or a tune), tuning, or in split.
    bool transmitting = false, tuneOn = false, split = false;
    QString recordingsRoot, clientName;
    bool callsignSet = true;
    SettingsState settings;
    std::optional<VfoState> vfo;
    QVector<FrontEndState> frontEnds;
    struct Over { QString folder; QStringList heard, notHeard; };
    std::optional<Over> lastOver;
    struct Audition {
        bool running = false;
        int done = 0, total = 0, results = 0;
        QString region;
        /// Transmitting Auditions: the mode, where the burst is ("quiet", "waitKey", "keyed",
        /// "unkey", "tail", "rest", ...), ms left in it (-1: none), and transmit time used.
        QString mode = "listen", phase = "idle";
        int countdownMs = -1, burstMs = 5000, txUsedMs = 0, txLimitMs = 60000, restMs = 0;
        bool overrun = false, tuneKeyed = false;
    };
    std::optional<Audition> audition;
    int directoryStations = 0;

    const FrontEndState *frontEnd(int i) const;
    static RackState parse(const QJsonObject &o);
};

/// One Front End's spectrum: dBm per bin, lowest frequency first.
struct Spectrum {
    double centreHz = 0, spanHz = 0;
    QVector<float> bins;
    /// Moves on with every new spectrum.
    quint64 serial = 0;
};

class EngineLink : public QObject {
    Q_OBJECT
public:
    explicit EngineLink(const QUrl &url, QObject *parent = nullptr);
    ~EngineLink() override;

    void start();
    bool connected() const { return m_state.has_value(); }
    const std::optional<RackState> &state() const { return m_state; }
    std::optional<Spectrum> spectrum(int index) const;

    /// Commands (dropped while the engine is away: its state on reconnect is the truth).
    void send(const QJsonObject &cmd);
    void arm(bool on) { send({{"cmd", "arm"}, {"on", on}}); }
    void muteOnTx(bool on) { send({{"cmd", "muteOnTx"}, {"on", on}}); }
    void solo(int index) { send({{"cmd", "solo"}, {"index", index}}); }
    void power(int index, bool on) { send({{"cmd", "power"}, {"index", index}, {"on", on}}); }
    void gain(int index, int value) { send({{"cmd", "gain"}, {"index", index}, {"value", std::clamp(value, 0, 120)}}); }
    void stations(int index) { send({{"cmd", "stations"}, {"index", index}}); }
    void autoPick(int index) { send({{"cmd", "auto"}, {"index", index}}); }
    void audition() { send({{"cmd", "audition"}}); }
    void auditionStop() { send({{"cmd", "auditionStop"}}); }
    /// Changes only the listening settings named in `values` (see ListenState).
    void listen(int index, QJsonObject values)
    {
        values["cmd"] = "listen";
        values["index"] = index;
        send(values);
    }
    /// Changes only the settings named in `values`: callsign, homeGrid, hearingThresholdDb, tci, radio, flexAddress, hamlibAddress,
    /// region, auditionGrid, auditionRadiusMiles, auditionSpreadMiles, auditionTx (with
    /// confirmTune the first time it is "tune"), auditionBurstSeconds, tuneDrivePercent.
    void settings(QJsonObject values)
    {
        values["cmd"] = "settings";
        send(values);
    }
    /// Asks the radio program to tune VFO A to this frequency (a face's main dial).
    void tune(double hz) { send({{"cmd", "tune"}, {"hz", std::round(hz)}}); }
    void pin(int index, const QString &host, int port, const QString &name)
    {
        send({{"cmd", "pin"}, {"index", index}, {"host", host}, {"port", port}, {"name", name}});
    }

signals:
    /// The state changed, or the engine went away (state() is then empty).
    void stateChanged();
    /// An attempt to reach the engine failed: nothing is listening (it is tried again every 2 s).
    void unreachable(const QString &why);
    void stationsArrived(int index, const QJsonArray &list);
    void refused(const QString &why);
    void audio(int index, int rate, const QVector<float> &samples);

private:
    void text(const QString &s);
    void binary(const QByteArray &b);

    QUrl m_url;
    QWebSocket m_socket;
    QTimer m_retry;
    bool m_opened = false;
    std::optional<RackState> m_state;
    QHash<int, Spectrum> m_spectra;
    quint64 m_serial = 0;
};

} // namespace rack
