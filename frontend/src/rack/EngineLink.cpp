// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "EngineLink.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtEndian>
#include <cmath>
#include <cstring>

namespace rack {

const FrontEndState *RackState::frontEnd(int i) const
{
    for (const auto &f : frontEnds)
        if (f.index == i) return &f;
    return nullptr;
}

static QStringList strings(const QJsonValue &v)
{
    QStringList out;
    for (const auto &x : v.toArray()) out << x.toString();
    return out;
}

RackState RackState::parse(const QJsonObject &o)
{
    RackState s;
    s.armed = o["armed"].toBool();
    s.muteOnTx = o["muteOnTx"].toBool();
    s.solo = o["solo"].toInt(-1);
    s.radioConnected = o["radioConnected"].toBool();
    s.keyed = o["keyed"].toBool();
    s.recordingsRoot = o["recordingsRoot"].toString();
    s.clientName = o["clientName"].toString();
    s.callsignSet = o["callsignSet"].toBool(true);
    s.transmitting = o["transmitting"].toBool();
    s.tuneOn = o["tuneOn"].toBool();
    s.split = o["split"].toBool();
    {
        const auto t = o["settings"].toObject();
        s.settings = SettingsState{t["tci"].toString(), t["homeGrid"].toString(), t["auditionGrid"].toString(),
                                   t["hasHome"].toBool(), t["hearingThresholdDb"].toDouble(15),
                                   t["auditionRadiusMiles"].toDouble(), t["auditionSpreadMiles"].toDouble(),
                                   t["auditionTx"].toString("listen"), t["auditionBurstSeconds"].toInt(5),
                                   t["tuneDrivePercent"].toInt(10), t["tuneConfirmed"].toBool()};
        s.settings.radio = t["radio"].toString("tci");
        s.settings.flexAddress = t["flexAddress"].toString();
        s.settings.hamlibAddress = t["hamlibAddress"].toString("127.0.0.1:4532");
        s.settings.radioDescription = t["radioDescription"].toString();
        s.settings.radioCanTune = t["radioCanTune"].toBool(true);
    }
    if (o["vfo"].isObject()) {
        const auto v = o["vfo"].toObject();
        s.vfo = VfoState{v["displayHz"].toDouble(), v["centerHz"].toDouble(), v["mode"].toString(),
                         v["supported"].toBool(true), v["filterLowHz"].toDouble(), v["filterHighHz"].toDouble()};
    }
    for (const auto &x : o["frontEnds"].toArray()) {
        const auto f = x.toObject();
        FrontEndState fe;
        fe.index = f["index"].toInt();
        fe.name = f["name"].toString();
        fe.host = f["host"].toString();
        fe.port = f["port"].toInt();
        fe.status = f["status"].toString();
        fe.detail = f["detail"].toString();
        fe.poweredOn = f["poweredOn"].toBool();
        if (f["sMeterDbm"].isDouble()) fe.sMeterDbm = f["sMeterDbm"].toDouble();
        fe.gain = f["gain"].toDouble();
        fe.recording = f["recording"].toBool();
        fe.autoPick = f["auto"].toBool();
        const auto l = f["listen"].toObject();
        fe.listen = ListenState{l["nr"].toInt(), l["notch"].toBool(), l["nb"].toBool(), l["snb"].toBool(),
                                l["apf"].toBool(), l["widthHz"].toInt(), l["shiftHz"].toInt(), l["agc"].toInt(3),
                                l["squelch"].toInt(), l["ritHz"].toInt(), l["rit"].toBool(), l["autoRf"].toBool(),
                                l["agcTopDb"].toInt(80), l["manualNotch"].toBool(), l["notchHz"].toInt(1000),
                                l["notchWidthHz"].toInt(100), l["nbThreshold"].toInt(50), l["apfGainDb"].toInt(6)};
        fe.listenLowHz = f["listenLowHz"].toDouble();
        fe.listenHighHz = f["listenHighHz"].toDouble();
        fe.overloaded = f["overloaded"].toBool();
        fe.adcOverflow = f["adcOverflow"].toBool();
        fe.timeLeftSeconds = f["timeLeftSeconds"].toInt(-1);
        fe.timeLimit = f["timeLimit"].toInt();
        s.frontEnds.push_back(fe);
    }
    if (o["lastOver"].isObject()) {
        const auto l = o["lastOver"].toObject();
        s.lastOver = Over{l["folder"].toString(), strings(l["heard"]), strings(l["notHeard"])};
    }
    if (o["audition"].isObject()) {
        const auto a = o["audition"].toObject();
        s.audition = Audition{a["running"].toBool(), a["done"].toInt(), a["total"].toInt(), a["results"].toInt(),
                              a["region"].toString(), a["mode"].toString("listen"), a["phase"].toString("idle"),
                              a["countdownMs"].toInt(-1), a["burstMs"].toInt(5000), a["txUsedMs"].toInt(),
                              a["txLimitMs"].toInt(60000), a["restMs"].toInt(), a["overrun"].toBool(),
                              a["tuneKeyed"].toBool()};
    }
    s.directoryStations = o["directoryStations"].toInt();
    return s;
}

EngineLink::EngineLink(const QUrl &url, QObject *parent) : QObject(parent), m_url(url)
{
    m_retry.setSingleShot(true);
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, [this] { m_socket.open(m_url); });
    connect(&m_socket, &QWebSocket::textMessageReceived, this, &EngineLink::text);
    connect(&m_socket, &QWebSocket::binaryMessageReceived, this, &EngineLink::binary);
    connect(&m_socket, &QWebSocket::disconnected, this, [this] {
        m_spectra.clear();
        if (m_state) {
            m_state.reset();
            emit stateChanged();
        }
        m_opened = false;
        m_retry.start();
    });
    connect(&m_socket, &QWebSocket::connected, this, [this] { m_opened = true; });
    // An attempt that fails before it opens (refused, or no answer) comes only as an error, with
    // no disconnected: try again from here too. An error on an open connection is followed by
    // disconnected, which retries.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const auto errorSignal = &QWebSocket::errorOccurred;
#else
    const auto errorSignal = qOverload<QAbstractSocket::SocketError>(&QWebSocket::error);
#endif
    connect(&m_socket, errorSignal, this, [this](QAbstractSocket::SocketError e) {
        if (m_opened) return;
        m_retry.start();
        // Only these mean nothing is listening; a connection cut while the window quits is not.
        if (e == QAbstractSocket::ConnectionRefusedError || e == QAbstractSocket::SocketTimeoutError)
            emit unreachable(m_socket.errorString());
    });
}

EngineLink::~EngineLink()
{
    // The socket outlives the state it reports into: nothing it says on closing is heard.
    m_socket.disconnect(this);
    m_retry.stop();
}

void EngineLink::start()
{
    m_socket.open(m_url);
}

void EngineLink::send(const QJsonObject &cmd)
{
    if (m_socket.state() == QAbstractSocket::ConnectedState)
        m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(cmd).toJson(QJsonDocument::Compact)));
}

std::optional<Spectrum> EngineLink::spectrum(int index) const
{
    const auto it = m_spectra.find(index);
    if (it == m_spectra.end()) return std::nullopt;
    return *it;
}

void EngineLink::text(const QString &s)
{
    const QJsonObject o = QJsonDocument::fromJson(s.toUtf8()).object();
    const QString type = o["type"].toString();
    if (type == "state") {
        m_state = RackState::parse(o);
        emit stateChanged();
    } else if (type == "stations") {
        emit stationsArrived(o["index"].toInt(), o["list"].toArray());
    } else if (type == "error") {
        emit refused(o["message"].toString());
    }
}

void EngineLink::binary(const QByteArray &b)
{
    // Nothing malformed is read: lengths are checked first.
    if (b.size() < 8) return;
    const auto *p = reinterpret_cast<const uchar *>(b.constData());
    const int index = p[1];
    const quint32 n = qFromLittleEndian<quint32>(p + 4);
    auto floats = [&](int at, int count) {
        QVector<float> out(count);
        for (int i = 0; i < count; ++i) {
            const quint32 bits = qFromLittleEndian<quint32>(p + at + 4 * i);
            std::memcpy(&out[i], &bits, 4);
        }
        return out;
    };
    if (p[0] == 1) {
        if (n == 0 || n > 65536 || b.size() < 24 + 4 * qsizetype(n)) return;
        double centre, span;
        const quint64 c = qFromLittleEndian<quint64>(p + 8), w = qFromLittleEndian<quint64>(p + 16);
        std::memcpy(&centre, &c, 8);
        std::memcpy(&span, &w, 8);
        if (!std::isfinite(centre) || !std::isfinite(span) || span <= 0) return;
        m_spectra[index] = Spectrum{centre, span, floats(24, int(n)), ++m_serial};
    } else if (p[0] == 2) {
        emit audio(index, int(n), floats(8, int((b.size() - 8) / 4)));
    }
}

} // namespace rack
