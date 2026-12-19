// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/RackConfig.h"

#include "directory/StationDirectory.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace kr::rack {

QString normalizeClientName(const QString &name) {
    const QString n = name.trimmed();
    return n.isEmpty() ? defaultClientName() : n;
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
    if (!c.hasHome && o.contains(u"homeGrid"))
        c.hasHome = kr::directory::gridToLatLon(o.value(u"homeGrid").toString(), &c.homeLatitude,
                                                &c.homeLongitude);
    c.directoryUrl = o.value(u"directoryUrl").toString();
    c.auditionRadiusMiles = o.value(u"auditionRadiusMiles").toDouble(0.0);
    c.auditionUsesProxy = o.value(u"auditionUsesProxy").toBool(false);
    c.auditionRegion = o.value(u"auditionRegion").toString(c.auditionRegion);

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
        list.append(j);
    }
    o[u"frontEnds"] = list;
    o[u"auditionRegion"] = c.auditionRegion;
    o[u"clientName"] = c.clientName;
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
