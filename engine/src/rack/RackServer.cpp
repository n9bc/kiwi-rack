// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/RackServer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QWebSocket>
#include <QtEndian>

#include <cstring>

namespace kr::rack {

namespace {
Q_LOGGING_CATEGORY(lcServer, "rack.server")

QString statusName(FrontEnd::Status s) {
    switch (s) {
    case FrontEnd::Status::Off: return QStringLiteral("off");
    case FrontEnd::Status::Connecting: return QStringLiteral("connecting");
    case FrontEnd::Status::Receiving: return QStringLiteral("receiving");
    case FrontEnd::Status::OutOfCoverage: return QStringLiteral("outOfCoverage");
    case FrontEnd::Status::Unavailable: return QStringLiteral("unavailable");
    }
    return {};
}

QString modeName(DemodMode m) {
    switch (m) {
    case DemodMode::LSB: return QStringLiteral("LSB");
    case DemodMode::USB: return QStringLiteral("USB");
    case DemodMode::CWL: return QStringLiteral("CWL");
    case DemodMode::CWU: return QStringLiteral("CWU");
    case DemodMode::AM: return QStringLiteral("AM");
    }
    return {};
}

// Binary message header: type, Front End index, two reserved bytes.
QByteArray header(quint8 type, int index, qsizetype payload) {
    QByteArray b;
    b.reserve(4 + payload);
    b.append(char(type));
    b.append(char(index));
    b.append(char(0));
    b.append(char(0));
    return b;
}

void appendLE(QByteArray &b, auto value) {
    const auto le = qToLittleEndian(value);
    b.append(reinterpret_cast<const char *>(&le), sizeof le);
}
}  // namespace

RackServer::RackServer(Rack &rack, QObject *parent)
    : QObject(parent), rack_(rack),
      server_(QStringLiteral("Nice Rack"), QWebSocketServer::NonSecureMode) {
    connect(&server_, &QWebSocketServer::newConnection, this, &RackServer::onNewConnection);
    stateTimer_.setInterval(200);
    connect(&stateTimer_, &QTimer::timeout, this, &RackServer::sendState);

    const auto &fes = rack_.frontEnds();
    for (int i = 0; i < int(fes.size()); ++i) {
        FrontEnd *fe = fes[size_t(i)].get();
        connect(fe, &FrontEnd::spectrum, this,
                [this, i](const QVector<float> &db, double centerHz, double spanHz) {
            if (clients_.isEmpty()) return;
            QByteArray b = header(1, i, 20 + db.size() * 4);
            appendLE(b, quint32(db.size()));
            appendLE(b, centerHz);
            appendLE(b, spanHz);
            for (float v : db) appendLE(b, v);
            broadcast(b);
        });
        connect(fe, &FrontEnd::audio, this, [this, i](const QVector<float> &samples) {
            if (clients_.isEmpty() || rack_.solo() != i) return;
            if (rack_.muteOnTx() && rack_.keyed()) return;     // Mute on TX
            QByteArray b = header(2, i, 4 + samples.size() * 4);
            appendLE(b, quint32(kr::dsp::Demodulator::kOutputRate));
            for (float v : samples) appendLE(b, v);
            broadcast(b);
        });
        connect(fe, &FrontEnd::statusChanged, this, &RackServer::sendState);
    }
    // A VFO move goes out soon, not at the next 5-a-second report, so every face's readout and
    // dial follow a spinning knob smoothly; at most 20 a second while it spins.
    vfoReport_.setInterval(50);
    vfoReport_.setSingleShot(true);
    connect(&vfoReport_, &QTimer::timeout, this, &RackServer::sendState);
    connect(&rack_.masterVfo(), &MasterVfo::tuningChanged, this, [this] {
        if (!vfoReport_.isActive()) vfoReport_.start();
    });
    connect(&rack_, &Rack::armedChanged, this, &RackServer::sendState);
    connect(&rack_, &Rack::settingsChanged, this, &RackServer::sendState);
    connect(&rack_, &Rack::overStarted, this, &RackServer::sendState);
    connect(&rack_, &Rack::overSaved, this, &RackServer::sendState);
    connect(&rack_, &Rack::radioConnectedChanged, this, &RackServer::sendState);
    connect(&rack_, &Rack::stationsChanged, this, &RackServer::sendState);
    connect(&rack_, &Rack::notice, this, [this](const QString &text) {
        for (QWebSocket *c : std::as_const(clients_)) sendError(c, text);
    });
}

RackServer::~RackServer() {
    for (QWebSocket *c : clients_) {
        c->disconnect(this);
        c->abort();
        delete c;
    }
    clients_.clear();
}

bool RackServer::listen(quint16 port) {
    if (!server_.listen(QHostAddress::LocalHost, port)) {
        qCWarning(lcServer) << "cannot listen on port" << port << server_.errorString();
        return false;
    }
    stateTimer_.start();
    qCInfo(lcServer) << "Front Ends connect to ws://127.0.0.1:" << server_.serverPort();
    return true;
}

void RackServer::onNewConnection() {
    while (QWebSocket *c = server_.nextPendingConnection()) {
        // Browsers always send an Origin; the Front End screens send none. A web
        // page open on this computer must not be able to drive the Rack.
        if (!c->origin().isEmpty()) {
            qCWarning(lcServer) << "refused a connection from" << c->origin();
            c->close(QWebSocketProtocol::CloseCodePolicyViolated, QStringLiteral("not allowed"));
            c->deleteLater();
            continue;
        }
        clients_.append(c);
        connect(c, &QWebSocket::textMessageReceived, this, &RackServer::onText);
        connect(c, &QWebSocket::disconnected, this, [this, c] {
            clients_.removeAll(c);
            c->deleteLater();
            // Nobody is watching: a transmitting Audition stops (ADR 0014).
            if (clients_.isEmpty() && rack_.audition().running() &&
                rack_.audition().mode() != kr::audition::TxMode::Listen)
                rack_.stopAudition();
        });
        c->sendTextMessage(QString::fromUtf8(stateJson()));
    }
}

void RackServer::onText(const QString &text) {
    const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString cmd = o.value(u"cmd").toString();
    const int index = o.value(u"index").toInt(-1);
    const auto &fes = rack_.frontEnds();
    FrontEnd *fe = (index >= 0 && index < int(fes.size())) ? fes[size_t(index)].get() : nullptr;
    if (cmd == u"arm") {
        rack_.setArmed(o.value(u"on").toBool());
    } else if (cmd == u"muteOnTx") {
        rack_.setMuteOnTx(o.value(u"on").toBool());
    } else if (cmd == u"solo") {
        rack_.setSolo(index);
    } else if (cmd == u"power" && fe) {
        if (o.value(u"on").toBool()) fe->powerOn();
        else fe->powerOff();
    } else if (cmd == u"gain" && fe) {
        fe->setManualGain(o.value(u"value").toInt(fe->manualGain()));
    } else if (cmd == u"stations" && fe) {
        QJsonObject reply;
        reply[u"type"] = QStringLiteral("stations");
        reply[u"index"] = index;
        reply[u"list"] = rack_.stationList(index);
        if (auto *c = qobject_cast<QWebSocket *>(sender()))
            c->sendTextMessage(QString::fromUtf8(QJsonDocument(reply).toJson(QJsonDocument::Compact)));
        return;
    } else if (cmd == u"pin" && fe) {
        QString err;
        if (!rack_.pin(index, o.value(u"host").toString(), o.value(u"port").toInt(8073),
                       o.value(u"name").toString(), &err))
            sendError(qobject_cast<QWebSocket *>(sender()), err);
    } else if (cmd == u"auto" && fe) {
        rack_.setAuto(index);
    } else if (cmd == u"listen" && fe) {
        // Only the keys sent change; the rest keep their values.
        rack_.setListen(index, listenFromJson(o, fe->listen()));
    } else if (cmd == u"settings") {
        auto *c = qobject_cast<QWebSocket *>(sender());
        if (o.contains(u"callsign")) rack_.setClientName(o.value(u"callsign").toString());
        if (o.contains(u"homeGrid") && !rack_.setHomeGrid(o.value(u"homeGrid").toString()))
            sendError(c, QStringLiteral("%1 is not a grid square").arg(o.value(u"homeGrid").toString()));
        if (o.contains(u"hearingThresholdDb"))
            rack_.setHearingThreshold(o.value(u"hearingThresholdDb").toDouble(rack_.config().hearingThresholdDb));
        if (o.contains(u"tci") && !rack_.setTciUrl(o.value(u"tci").toString()))
            sendError(c, QStringLiteral("%1 is not a TCI address (ws://host:port)").arg(o.value(u"tci").toString()));
        {
            QString why;
            if (o.contains(u"flexAddress") && !rack_.setRadioAddress(kr::radio::Kind::Flex, o.value(u"flexAddress").toString(), &why))
                sendError(c, why);
            if (o.contains(u"hamlibAddress") && !rack_.setRadioAddress(kr::radio::Kind::Hamlib, o.value(u"hamlibAddress").toString(), &why))
                sendError(c, why);
            // After the addresses, so a new radio opens at its new address.
            if (o.contains(u"radio") && !rack_.setRadio(o.value(u"radio").toString(), QString(), &why))
                sendError(c, why);
        }
        if (o.contains(u"region")) rack_.setAuditionRegion(o.value(u"region").toString());
        if (o.contains(u"auditionBurstSeconds"))
            rack_.setAuditionBurstSeconds(o.value(u"auditionBurstSeconds").toInt(rack_.config().auditionBurstSeconds));
        if (o.contains(u"tuneDrivePercent"))
            rack_.setTuneDrivePercent(o.value(u"tuneDrivePercent").toInt(rack_.config().tuneDrivePercent));
        if (o.contains(u"auditionTx")) {
            QString why;
            if (!rack_.setAuditionTx(o.value(u"auditionTx").toString(), o.value(u"confirmTune").toBool(), &why))
                sendError(c, why);
        }
        if (o.contains(u"auditionGrid") || o.contains(u"auditionRadiusMiles") || o.contains(u"auditionSpreadMiles")) {
            const RackConfig &cfg = rack_.config();
            const QString grid = o.value(u"auditionGrid").toString(cfg.auditionGrid);
            if (!rack_.setAuditionArea(grid, o.value(u"auditionRadiusMiles").toDouble(cfg.auditionRadiusMiles),
                                       o.value(u"auditionSpreadMiles").toDouble(cfg.auditionSpreadMiles)))
                sendError(c, QStringLiteral("%1 is not a grid square").arg(grid));
        }
    } else if (cmd == u"callsign") {
        rack_.setClientName(o.value(u"value").toString());
    } else if (cmd == u"region") {
        rack_.setAuditionRegion(o.value(u"value").toString());
    } else if (cmd == u"audition") {
        QString why;
        if (!rack_.runAudition(&why, true)) sendError(qobject_cast<QWebSocket *>(sender()), why);
    } else if (cmd == u"tune") {
        QString why;
        if (!rack_.tuneRadio(o.value(u"hz").toDouble(), &why)) sendError(qobject_cast<QWebSocket *>(sender()), why);
        return;     // the state follows when the radio reports its new frequency
    } else if (cmd == u"auditionStop") {
        rack_.stopAudition();
    } else if (cmd == u"auditionRestart") {
        QString why;
        if (!rack_.restartAudition(&why, true)) sendError(qobject_cast<QWebSocket *>(sender()), why);
    } else {
        qCInfo(lcServer) << "unknown command" << text.left(200);
        return;
    }
    sendState();
}

QByteArray RackServer::stateJson() const {
    QJsonObject s;
    s[u"type"] = QStringLiteral("state");
    s[u"armed"] = rack_.armed();
    s[u"muteOnTx"] = rack_.muteOnTx();
    s[u"solo"] = rack_.solo();
    s[u"radioConnected"] = rack_.radioConnected();
    s[u"keyed"] = rack_.keyed();
    s[u"recordingsRoot"] = rack_.recordingsRoot();
    s[u"clientName"] = rack_.clientName();
    s[u"callsignSet"] = rack_.callsignSet();
    s[u"transmitting"] = rack_.transmitting();
    s[u"tuneOn"] = rack_.tuneOn();
    s[u"split"] = rack_.masterVfo().split();
    {
        const RackConfig &cfg = rack_.config();
        QJsonObject set;
        set[u"tci"] = cfg.tci.toString();
        set[u"radio"] = kr::radio::kindName(cfg.radio);
        set[u"flexAddress"] = cfg.flexAddress;
        set[u"hamlibAddress"] = cfg.hamlibAddress;
        set[u"radioCanTune"] = rack_.radioCanTune();
        set[u"radioDescription"] = rack_.radioDescription();
        set[u"homeGrid"] = cfg.homeGrid;
        set[u"hasHome"] = cfg.hasHome;
        set[u"hearingThresholdDb"] = cfg.hearingThresholdDb;
        set[u"auditionGrid"] = cfg.auditionGrid;
        set[u"auditionRadiusMiles"] = cfg.auditionRadiusMiles;
        set[u"auditionSpreadMiles"] = cfg.auditionSpreadMiles;
        set[u"auditionTx"] = cfg.auditionTx;
        set[u"auditionBurstSeconds"] = cfg.auditionBurstSeconds;
        set[u"tuneDrivePercent"] = cfg.tuneDrivePercent;
        set[u"tuneConfirmed"] = cfg.tuneConfirmed;
        s[u"settings"] = set;
    }
    const Tuning t = rack_.masterVfo().tuning();
    QJsonObject v;
    v[u"displayHz"] = rack_.masterVfo().displayHz();
    v[u"centerHz"] = t.centerHz;
    // A data mode keeps its own name: it is heard as USB or LSB.
    v[u"mode"] = t.supported && !t.modeName.startsWith(u"DIG") ? modeName(t.mode) : t.modeName;
    v[u"supported"] = t.supported;
    v[u"filterLowHz"] = t.filterLowHz;
    v[u"filterHighHz"] = t.filterHighHz;
    s[u"vfo"] = v;
    QJsonArray list;
    const auto &fes = rack_.frontEnds();
    for (int i = 0; i < int(fes.size()); ++i) {
        const FrontEnd &fe = *fes[size_t(i)];
        QJsonObject f;
        f[u"index"] = i;
        f[u"name"] = fe.favorite().name;
        f[u"host"] = fe.favorite().host;
        f[u"port"] = fe.favorite().port;
        f[u"status"] = statusName(fe.status());
        f[u"detail"] = fe.statusDetail();
        f[u"poweredOn"] = fe.poweredOn();
        f[u"kiwiHz"] = fe.kiwiFrequencyHz();
        f[u"sMeterDbm"] = fe.sMeterDbm();
        f[u"gain"] = fe.manualGain();
        f[u"recording"] = fe.recording();
        f[u"delaySeconds"] = fe.delaySeconds();
        f[u"auto"] = fe.favorite().autoPick;
        f[u"listen"] = listenToJson(fe.listen());
        const auto [lo, hi] = fe.listeningFilter();
        f[u"listenLowHz"] = lo;
        f[u"listenHighHz"] = hi;
        f[u"overloaded"] = fe.overloaded();
        f[u"adcOverflow"] = fe.adcOverflow();
        f[u"timeLeftSeconds"] = fe.timeLeftSeconds();
        f[u"timeLimit"] = fe.timeLimitType();
        list.append(f);
    }
    s[u"frontEnds"] = list;
    auto &aud = const_cast<Rack &>(rack_).audition();
    QJsonObject a;
    a[u"running"] = aud.running();
    a[u"done"] = aud.done();
    a[u"total"] = aud.total();
    a[u"frequencyHz"] = aud.frequencyHz();
    a[u"results"] = int(aud.results().size());
    a[u"region"] = rack_.auditionRegion();
    a[u"mode"] = kr::audition::txModeName(aud.running() ? aud.mode()
                                                         : kr::audition::txModeFromName(rack_.config().auditionTx));
    a[u"phase"] = kr::audition::Audition::phaseName(aud.phase());
    a[u"countdownMs"] = aud.countdownMs();
    a[u"burstMs"] = aud.burstMs();
    a[u"txUsedMs"] = aud.txUsedMs();
    a[u"txLimitMs"] = kr::audition::Audition::kMaxTotalTxMs;
    a[u"restMs"] = aud.restRemainingMs();
    a[u"overrun"] = aud.overrun();
    a[u"tuneKeyed"] = rack_.tuneKeyedByRack();
    s[u"audition"] = a;
    s[u"directoryStations"] = int(const_cast<Rack &>(rack_).directory().stations().size());
    const OverSummary &o = rack_.lastOver();
    if (!o.folder.isEmpty()) {
        QJsonObject last;
        last[u"folder"] = o.folder;
        last[u"heard"] = QJsonArray::fromStringList(o.heard);
        last[u"notHeard"] = QJsonArray::fromStringList(o.notHeard);
        s[u"lastOver"] = last;
    }
    return QJsonDocument(s).toJson(QJsonDocument::Compact);
}

void RackServer::sendError(QWebSocket *client, const QString &message) {
    if (!client) return;
    QJsonObject o;
    o[u"type"] = QStringLiteral("error");
    o[u"message"] = message;
    client->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
}

void RackServer::sendState() {
    if (clients_.isEmpty()) return;
    const QString json = QString::fromUtf8(stateJson());
    for (QWebSocket *c : std::as_const(clients_)) c->sendTextMessage(json);
}

void RackServer::broadcast(const QByteArray &binary) {
    for (QWebSocket *c : std::as_const(clients_)) {
        // Drop frames for a screen that has fallen behind, rather than queueing.
        if (c->bytesToWrite() > 4 * 1024 * 1024) continue;
        c->sendBinaryMessage(binary);
    }
}

}  // namespace kr::rack
