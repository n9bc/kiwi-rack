// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/RackConfig.h"

#include "directory/StationDirectory.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>

namespace kr::rack {

QString normalizeClientName(const QString &name) {
    const QString n = name.trimmed();
    return n.isEmpty() ? defaultClientName() : n;
}

QJsonObject listenToJson(const ListenConfig &l) {
    QJsonObject o;
    o[u"nr"] = l.nr;
    o[u"notch"] = l.notch;
    o[u"nb"] = l.nb;
    o[u"snb"] = l.snb;
    o[u"apf"] = l.apf;
    o[u"apfGainDb"] = l.apfGainDb;
    o[u"widthHz"] = l.widthHz;
    o[u"shiftHz"] = l.shiftHz;
    o[u"agc"] = l.agc;
    o[u"agcTopDb"] = l.agcTopDb;
    o[u"squelch"] = l.squelch;
    o[u"rit"] = l.rit;
    o[u"ritHz"] = l.ritHz;
    o[u"autoRf"] = l.autoRf;
    o[u"manualNotch"] = l.manualNotch;
    o[u"notchHz"] = l.notchHz;
    o[u"notchWidthHz"] = l.notchWidthHz;
    o[u"nbThreshold"] = l.nbThreshold;
    return o;
}

ListenConfig listenFromJson(const QJsonObject &o, ListenConfig l) {
    if (o.contains(u"nr")) l.nr = std::clamp(o.value(u"nr").toInt(), 0, 2);
    if (o.contains(u"notch")) l.notch = o.value(u"notch").toBool();
    if (o.contains(u"nb")) l.nb = o.value(u"nb").toBool();
    if (o.contains(u"snb")) l.snb = o.value(u"snb").toBool();
    if (o.contains(u"apf")) l.apf = o.value(u"apf").toBool();
    if (o.contains(u"apfGainDb")) l.apfGainDb = std::clamp(o.value(u"apfGainDb").toInt(), 0, 20);
    if (o.contains(u"widthHz")) l.widthHz = std::clamp(o.value(u"widthHz").toInt(), 0, 10000);
    if (o.contains(u"shiftHz")) l.shiftHz = std::clamp(o.value(u"shiftHz").toInt(), -3000, 3000);
    if (o.contains(u"agc")) l.agc = std::clamp(o.value(u"agc").toInt(), 0, 4);
    if (o.contains(u"agcTopDb")) l.agcTopDb = std::clamp(o.value(u"agcTopDb").toInt(), 20, 120);
    if (o.contains(u"squelch")) l.squelch = std::clamp(o.value(u"squelch").toInt(), 0, 100);
    if (o.contains(u"rit")) l.rit = o.value(u"rit").toBool();
    if (o.contains(u"ritHz")) l.ritHz = std::clamp(o.value(u"ritHz").toInt(), -9999, 9999);
    if (o.contains(u"autoRf")) l.autoRf = o.value(u"autoRf").toBool();
    if (o.contains(u"manualNotch")) l.manualNotch = o.value(u"manualNotch").toBool();
    if (o.contains(u"notchHz")) l.notchHz = std::clamp(o.value(u"notchHz").toInt(), 100, 4000);
    if (o.contains(u"notchWidthHz")) l.notchWidthHz = std::clamp(o.value(u"notchWidthHz").toInt(), 20, 600);
    if (o.contains(u"nbThreshold")) l.nbThreshold = std::clamp(o.value(u"nbThreshold").toInt(), 0, 100);
    return l;
}

std::optional<RackConfig> parseRackConfig(const QByteArray &json, QString *error) {
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (!doc.isObject()) {
        if (error) *error = pe.errorString();
        return std::nullopt;
    }
    const QJsonObject o = doc.object();
    RackConfig c;
    if (o.contains(u"tci")) c.tci = QUrl(o.value(u"tci").toString());
    kr::radio::kindFromName(o.value(u"radio").toString(), &c.radio);    // unknown: stays TCI
    c.flexAddress = o.value(u"flexAddress").toString().trimmed();
    if (o.contains(u"hamlibAddress")) c.hamlibAddress = o.value(u"hamlibAddress").toString().trimmed();
    c.recordingsRoot = o.value(u"recordingsRoot").toString();
    c.clientName = normalizeClientName(o.value(u"clientName").toString());
    c.hearingThresholdDb = o.value(u"hearingThresholdDb").toDouble(c.hearingThresholdDb);
    c.assumedDelaySeconds = o.value(u"assumedDelaySeconds").toDouble(c.assumedDelaySeconds);
    c.tailSeconds = o.value(u"tailSeconds").toDouble(c.tailSeconds);
    c.armed = o.value(u"armed").toBool(false);
    const QJsonObject home = o.value(u"home").toObject();
    if (home.contains(u"lat") && home.contains(u"lon")) {
        c.hasHome = true;
        c.homeLatitude = home.value(u"lat").toDouble();
        c.homeLongitude = home.value(u"lon").toDouble();
    }
    if (!c.hasHome && o.contains(u"homeGrid")) {
        c.hasHome = kr::directory::gridToLatLon(o.value(u"homeGrid").toString(), &c.homeLatitude,
                                                &c.homeLongitude);
        if (c.hasHome) c.homeGrid = o.value(u"homeGrid").toString();
    }
    c.directoryUrl = o.value(u"directoryUrl").toString();
    c.auditionRadiusMiles = o.value(u"auditionRadiusMiles").toDouble(0.0);
    c.auditionUsesProxy = o.value(u"auditionUsesProxy").toBool(false);
    c.auditionRegion = o.value(u"auditionRegion").toString(c.auditionRegion);
    c.tuneConfirmed = o.value(u"tuneConfirmed").toBool(false);
    c.auditionTx = o.value(u"auditionTx").toString(c.auditionTx);
    if (c.auditionTx != u"manual" && !(c.auditionTx == u"tune" && c.tuneConfirmed))
        c.auditionTx = QStringLiteral("listen");
    c.auditionBurstSeconds = std::clamp(o.value(u"auditionBurstSeconds").toInt(c.auditionBurstSeconds), 2, 10);
    c.tuneDrivePercent = std::clamp(o.value(u"tuneDrivePercent").toInt(c.tuneDrivePercent), 1, 25);
    c.auditionGrid = o.value(u"auditionGrid").toString();
    c.auditionSpreadMiles = std::max(0.0, o.value(u"auditionSpreadMiles").toDouble(0.0));

    QSet<QString> seen;
    for (const QJsonValue &v : o.value(u"frontEnds").toArray()) {
        const QJsonObject f = v.toObject();
        FavoriteConfig fc;
        fc.host = f.value(u"host").toString();
        fc.port = f.value(u"port").toInt(8073);
        fc.name = f.value(u"name").toString(fc.host);
        fc.manualGain = f.value(u"manualGain").toInt(50);
        fc.poweredOn = f.value(u"poweredOn").toBool(true);
        fc.autoPick = f.value(u"auto").toBool(false);
        fc.listen = listenFromJson(f.value(u"listen").toObject());
        if (fc.host.isEmpty() && !fc.autoPick) continue;
        // One Front End per Remote Receiver (ADR 0009).
        const QString key = QStringLiteral("%1:%2").arg(fc.host.toLower()).arg(fc.port);
        if (!fc.host.isEmpty() && seen.contains(key)) {
            if (error) *error = QStringLiteral("%1 is the Favorite of two Front Ends").arg(key);
            return std::nullopt;
        }
        seen.insert(key);
        c.frontEnds.append(fc);
    }
    if (c.frontEnds.size() > RackConfig::kMaxFrontEnds) {
        if (error) *error = QStringLiteral("at most %1 Front Ends").arg(RackConfig::kMaxFrontEnds);
        return std::nullopt;
    }
    return c;
}

bool saveRackConfig(const QString &path, const RackConfig &c, QString *error) {
    QJsonObject o;
    {
        QFile in(path);
        if (in.open(QIODevice::ReadOnly)) o = QJsonDocument::fromJson(in.readAll()).object();
    }
    QJsonArray list;
    for (const FavoriteConfig &f : c.frontEnds) {
        QJsonObject j;
        j[u"name"] = f.name;
        j[u"host"] = f.host;
        j[u"port"] = f.port;
        j[u"manualGain"] = f.manualGain;
        j[u"poweredOn"] = f.poweredOn;
        if (f.autoPick) j[u"auto"] = true;
        if (f.listen != ListenConfig{}) j[u"listen"] = listenToJson(f.listen);
        list.append(j);
    }
    o[u"frontEnds"] = list;
    o[u"auditionRegion"] = c.auditionRegion;
    o[u"auditionTx"] = c.auditionTx;
    o[u"auditionBurstSeconds"] = c.auditionBurstSeconds;
    o[u"tuneDrivePercent"] = c.tuneDrivePercent;
    o[u"tuneConfirmed"] = c.tuneConfirmed;
    o[u"clientName"] = c.clientName;
    o[u"tci"] = c.tci.toString();
    o[u"radio"] = kr::radio::kindName(c.radio);
    o[u"flexAddress"] = c.flexAddress;
    o[u"hamlibAddress"] = c.hamlibAddress;
    o[u"hearingThresholdDb"] = c.hearingThresholdDb;
    o[u"auditionRadiusMiles"] = c.auditionRadiusMiles;
    o[u"auditionSpreadMiles"] = c.auditionSpreadMiles;
    if (c.auditionGrid.isEmpty()) o.remove(u"auditionGrid");
    else o[u"auditionGrid"] = c.auditionGrid;
    if (!c.homeGrid.isEmpty()) {
        // A grid set in Settings replaces an older exact position.
        o[u"homeGrid"] = c.homeGrid;
        o.remove(u"home");
    }
    QFile out(path + QStringLiteral(".tmp"));
    if (!out.open(QIODevice::WriteOnly) ||
        out.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) < 0) {
        if (error) *error = out.errorString();
        return false;
    }
    out.close();
    QFile::remove(path);
    if (!QFile::rename(out.fileName(), path)) {
        if (error) *error = QStringLiteral("cannot replace %1").arg(path);
        return false;
    }
    return true;
}

std::optional<RackConfig> loadRackConfig(const QString &path, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return std::nullopt;
    }
    return parseRackConfig(f.readAll(), error);
}

}  // namespace kr::rack
