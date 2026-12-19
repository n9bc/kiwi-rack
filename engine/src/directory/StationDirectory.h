// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the public KiwiSDR directory (HANDOFF Verified facts, ADR 0009, 0012).
#pragma once

#include <QDateTime>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

namespace kr::directory {

struct Station {
    QString name;
    QString host;
    int port = 8073;
    bool hasGps = false;
    double latitude = 0.0;
    double longitude = 0.0;
    double snrDb = 0.0;           // the directory's HF SNR: a whole-band figure
    int users = 0;
    int usersMax = 0;
    bool offline = false;
    double minHz = 0.0;
    double maxHz = 30e6;
    QString location;
    QString antenna;
    // Channels open to non-browser clients like the Rack ("ext_api"); -1 when not listed.
    int apiChannels = -1;

    QString key() const { return QStringLiteral("%1:%2").arg(host.toLower()).arg(port); }
    int freeChannels() const { return usersMax - users; }
    bool covers(double hz) const { return hz >= minHz && hz <= maxHz; }
    // Reached through the shared kiwisdr.com proxy rather than directly.
    bool viaProxy() const { return host.endsWith(QLatin1String("proxy.kiwisdr.com"), Qt::CaseInsensitive); }
};

// Parses the directory list: a JSON array of station objects, optionally
// wrapped in JavaScript ("var kiwisdr_com = [ ... ];").
QList<Station> parseDirectory(const QByteArray &text);

// Great-circle distance in statute miles.
double milesBetween(double lat1, double lon1, double lat2, double lon2);

// Audition regions. Decided from the station's GPS position, with its
// location text ruling out Canada and Mexico near the US border.
enum class Region { UnitedStates, Australia, World };
Region regionFromName(const QString &name);     // "us", "au", "world"
QString regionName(Region region);
bool inRegion(const Station &station, Region region);

// Converts a Maidenhead locator (4 or 6 characters) to the centre of its square.
bool gridToLatLon(const QString &grid, double *lat, double *lon);

// Parses a "(lat, lon)" GPS string.
bool parseGps(const QString &text, double *lat, double *lon);

class StationDirectory : public QObject {
    Q_OBJECT
public:
    static constexpr const char *kDefaultUrl = "http://rx.linkfanel.net/kiwisdr_com.js";

    explicit StationDirectory(QUrl url = QUrl(QString::fromLatin1(kDefaultUrl)),
                              QString cacheFile = {}, QObject *parent = nullptr);

    // Loads the cache, then fetches now and every 30 minutes.
    void start();
    void refresh();
    const QList<Station> &stations() const { return stations_; }
    void setStations(QList<Station> stations);     // for tests
    QDateTime fetchedUtc() const { return fetched_; }

signals:
    void updated();

private:
    QUrl url_;
    QString cacheFile_;
    QNetworkAccessManager net_;
    QList<Station> stations_;
    QDateTime fetched_;
    QTimer timer_;
};

}  // namespace kr::directory
