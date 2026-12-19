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

struct FrontEndState {
    int index = 0;
    QString name, host, status, detail;
    int port = 0;
    bool poweredOn = false;
    std::optional<double> sMeterDbm;
    double gain = 0;
    bool recording = false;
    bool autoPick = false;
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
    QString recordingsRoot;
    std::optional<VfoState> vfo;
    QVector<FrontEndState> frontEnds;
    struct Over { QString folder; QStringList heard, notHeard; };
    std::optional<Over> lastOver;
    struct Audition { bool running = false; int done = 0, total = 0, results = 0; };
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
