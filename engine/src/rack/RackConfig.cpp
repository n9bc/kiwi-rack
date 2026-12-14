#include "rack/RackConfig.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace kr::rack {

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
    c.clientName = o.value(u"clientName").toString(c.clientName);
    c.hearingThresholdDb = o.value(u"hearingThresholdDb").toDouble(c.hearingThresholdDb);
    c.assumedDelaySeconds = o.value(u"assumedDelaySeconds").toDouble(c.assumedDelaySeconds);
    c.tailSeconds = o.value(u"tailSeconds").toDouble(c.tailSeconds);
    c.armed = o.value(u"armed").toBool(false);

    QSet<QString> seen;
    for (const QJsonValue &v : o.value(u"frontEnds").toArray()) {
        const QJsonObject f = v.toObject();
        FavoriteConfig fc;
        fc.host = f.value(u"host").toString();
        fc.port = f.value(u"port").toInt(8073);
        fc.name = f.value(u"name").toString(fc.host);
        fc.manualGain = f.value(u"manualGain").toInt(50);
        fc.poweredOn = f.value(u"poweredOn").toBool(true);
        if (fc.host.isEmpty()) continue;
        // One Front End per Remote Receiver (ADR 0009).
        const QString key = QStringLiteral("%1:%2").arg(fc.host.toLower()).arg(fc.port);
        if (seen.contains(key)) {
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

std::optional<RackConfig> loadRackConfig(const QString &path, QString *error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return std::nullopt;
    }
    return parseRackConfig(f.readAll(), error);
}

}  // namespace kr::rack
