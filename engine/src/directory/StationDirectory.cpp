// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "directory/StationDirectory.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QRegularExpression>

#include <cmath>

namespace kr::directory {

namespace {
Q_LOGGING_CATEGORY(lcDir, "rack.directory")

int toInt(const QJsonValue &v, int fallback = 0) {
    if (v.isDouble()) return v.toInt();
    bool ok = false;
    const int n = v.toString().trimmed().toInt(&ok);
    return ok ? n : fallback;
}
}  // namespace

bool parseGps(const QString &text, double *lat, double *lon) {
    static const QRegularExpression re(QStringLiteral(R"(\(?\s*(-?[\d.]+)\s*,\s*(-?[\d.]+)\s*\)?)"));
    const auto m = re.match(text);
    if (!m.hasMatch()) return false;
    bool a = false, b = false;
    *lat = m.captured(1).toDouble(&a);
    *lon = m.captured(2).toDouble(&b);
    return a && b && !(*lat == 0.0 && *lon == 0.0);
}

Region regionFromName(const QString &name) {
    const QString n = name.trimmed().toLower();
    if (n == u"au" || n == u"australia") return Region::Australia;
    if (n == u"world" || n == u"worldwide") return Region::World;
    return Region::UnitedStates;
}

QString regionName(Region region) {
    switch (region) {
    case Region::UnitedStates: return QStringLiteral("us");
    case Region::Australia: return QStringLiteral("au");
    case Region::World: return QStringLiteral("world");
    }
    return {};
}

bool inRegion(const Station &s, Region region) {
    if (region == Region::World) return true;
    if (!s.hasGps) return false;
    const double la = s.latitude, lo = s.longitude;
    if (region == Region::Australia) return la > -44.5 && la < -9.0 && lo > 112.0 && lo < 154.5;
    static const QRegularExpression notUs(
        QStringLiteral(R"(\b(canada|ontario|quebec|qu[eé]bec|manitoba|saskatchewan|alberta|british columbia|new brunswick|nova scotia|mexico|m[eé]xico)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    const QString where = s.location + QLatin1Char(' ') + s.name;
    if (notUs.match(where).hasMatch()) return false;
    const bool lower48 = la > 24.3 && la < 49.4 && lo > -125.0 && lo < -66.8;
    const bool alaska = la > 51.0 && la < 72.0 && lo > -170.0 && lo < -129.0;
    const bool hawaii = la > 18.5 && la < 22.5 && lo > -161.0 && lo < -154.0;
    return lower48 || alaska || hawaii;
}

bool gridToLatLon(const QString &grid, double *lat, double *lon) {
    const QString g = grid.trimmed().toUpper();
    if (g.size() != 4 && g.size() != 6) return false;
    const auto in = [](QChar c, char a, char z) { return c.toLatin1() >= a && c.toLatin1() <= z; };
    if (!in(g[0], 'A', 'R') || !in(g[1], 'A', 'R') || !in(g[2], '0', '9') || !in(g[3], '0', '9')) return false;
    double lo = (g[0].toLatin1() - 'A') * 20.0 - 180.0 + (g[2].toLatin1() - '0') * 2.0;
    double la = (g[1].toLatin1() - 'A') * 10.0 - 90.0 + (g[3].toLatin1() - '0') * 1.0;
    if (g.size() == 6) {
        if (!in(g[4], 'A', 'X') || !in(g[5], 'A', 'X')) return false;
        lo += (g[4].toLatin1() - 'A') * (2.0 / 24.0) + 1.0 / 24.0;
        la += (g[5].toLatin1() - 'A') * (1.0 / 24.0) + 0.5 / 24.0;
    } else {
        lo += 1.0;
        la += 0.5;
    }
    *lat = la;
    *lon = lo;
    return true;
}

double milesBetween(double lat1, double lon1, double lat2, double lon2) {
    constexpr double kEarthMiles = 3958.8;
    const double r = M_PI / 180.0;
    const double dlat = (lat2 - lat1) * r, dlon = (lon2 - lon1) * r;
    const double h = std::sin(dlat / 2) * std::sin(dlat / 2)
                     + std::cos(lat1 * r) * std::cos(lat2 * r) * std::sin(dlon / 2) * std::sin(dlon / 2);
    return 2 * kEarthMiles * std::asin(std::min(1.0, std::sqrt(h)));
}

QList<Station> parseDirectory(const QByteArray &text) {
    const qsizetype a = text.indexOf('['), b = text.lastIndexOf(']');
    if (a < 0 || b <= a) return {};
    QByteArray json = text.mid(a, b - a + 1);
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (!doc.isArray()) {
        // Tolerate JavaScript trailing commas.
        static const QRegularExpression trailing(QStringLiteral(R"(,\s*([\]}]))"));
        json = QString::fromUtf8(json).replace(trailing, QStringLiteral("\\1")).toUtf8();
        doc = QJsonDocument::fromJson(json, &pe);
        if (!doc.isArray()) {
            qCWarning(lcDir) << "cannot parse the directory:" << pe.errorString();
            return {};
        }
    }
    QList<Station> out;
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        const QUrl url(o.value(u"url").toString());
        if (url.host().isEmpty()) continue;
        Station s;
        s.host = url.host();
        s.port = url.port(url.scheme() == u"https" ? 443 : 8073);
        s.name = o.value(u"name").toString(s.host).trimmed();
        s.hasGps = parseGps(o.value(u"gps").toString(), &s.latitude, &s.longitude);
        // "snr" is "all,hf" in dB; use the HF figure when there is one.
        const QStringList snr = o.value(u"snr").toString().split(u',');
        if (!snr.isEmpty()) s.snrDb = snr.last().trimmed().toDouble();
        s.users = toInt(o.value(u"users"));
        s.usersMax = toInt(o.value(u"users_max"));
        const QJsonValue off = o.value(u"offline");
        s.offline = off.isBool() ? off.toBool() : off.toString().compare(u"yes", Qt::CaseInsensitive) == 0;
        const QStringList bands = o.value(u"bands").toString().split(u'-');
        if (bands.size() == 2) {
            bool lo = false, hi = false;
            const double l = bands[0].toDouble(&lo), h = bands[1].toDouble(&hi);
            if (lo && hi && h > l) { s.minHz = l; s.maxHz = h; }
        }
        s.location = o.value(u"loc").toString();
        s.antenna = o.value(u"antenna").toString();
        if (o.contains(u"ext_api")) s.apiChannels = toInt(o.value(u"ext_api"), -1);
        out.append(s);
    }
    return out;
}

StationDirectory::StationDirectory(QUrl url, QString cacheFile, QObject *parent)
    : QObject(parent), url_(std::move(url)), cacheFile_(std::move(cacheFile)) {
    timer_.setInterval(30 * 60 * 1000);
    connect(&timer_, &QTimer::timeout, this, &StationDirectory::refresh);
}

void StationDirectory::start() {
    if (!cacheFile_.isEmpty()) {
        QFile f(cacheFile_);
        if (f.open(QIODevice::ReadOnly)) {
            stations_ = parseDirectory(f.readAll());
            if (!stations_.isEmpty()) emit updated();
        }
    }
    refresh();
    timer_.start();
}

void StationDirectory::setStations(QList<Station> stations) {
    stations_ = std::move(stations);
    fetched_ = QDateTime::currentDateTimeUtc();
    emit updated();
}

void StationDirectory::refresh() {
    QNetworkRequest req(url_);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NiceRack"));
    req.setTransferTimeout(30000);
    QNetworkReply *reply = net_.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qCWarning(lcDir) << "directory fetch failed:" << reply->errorString();
            return;
        }
        const QByteArray body = reply->readAll();
        QList<Station> list = parseDirectory(body);
        if (list.isEmpty()) return;
        if (!cacheFile_.isEmpty()) {
            QFile f(cacheFile_);
            if (f.open(QIODevice::WriteOnly)) f.write(body);
        }
        qCInfo(lcDir) << list.size() << "stations in the directory";
        setStations(std::move(list));
    });
}

}  // namespace kr::directory
