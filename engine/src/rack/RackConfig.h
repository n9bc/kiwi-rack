// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the engine's settings file (JSON).
//
// {
//   "tci": "ws://127.0.0.1:40001",
//   "recordingsRoot": "~/Lyra/Rack",
//   "clientName": "KA0XYZ",
//   "hearingThresholdDb": 15,
//   "assumedDelaySeconds": 1.5,
//   "armed": false,
//   "frontEnds": [ { "name": "Twente", "host": "kiwi.example.org", "port": 8073,
//                    "manualGain": 50, "poweredOn": true } ]
// }
#pragma once

#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

namespace kr::rack {

struct FavoriteConfig {
    QString name;          // the user's name for the Favorite (file names use it)
    QString host;
    int port = 8073;
    int manualGain = 50;   // Kiwi manual gain, 0-120
    bool poweredOn = true;
    bool autoPick = false; // filled by Audition (ADR 0012) instead of pinned
};

// The callsign Nice Rack connects with until the user sets their own.
inline QString defaultClientName() { return QStringLiteral("KA0XYZ"); }
// Trims the callsign the user typed; an empty one becomes defaultClientName().
QString normalizeClientName(const QString &name);

struct RackConfig {
    QUrl tci = QUrl(QStringLiteral("ws://127.0.0.1:40001"));
    QString recordingsRoot;            // empty: ~/Lyra/Rack
    // The callsign every Kiwi owner sees (ident_user). Users set their own.
    QString clientName = defaultClientName();
    double hearingThresholdDb = 15.0;
    // Used for a Kiwi whose delay cannot be measured (no GPS timestamps).
    double assumedDelaySeconds = 1.5;
    double tailSeconds = 2.0;          // recording continues this long after unkey
    bool armed = false;
    QList<FavoriteConfig> frontEnds;
    // The user's location, for distances in the station picker.
    bool hasHome = false;
    double homeLatitude = 0.0;
    double homeLongitude = 0.0;
    QString directoryUrl;              // empty: the default directory
    double auditionRadiusMiles = 0.0;  // 0: no limit
    // Kiwis behind the shared kiwisdr.com proxy refused every connection from
    // the user's Mac, so Audition skips them unless this is set.
    bool auditionUsesProxy = false;
    QString auditionRegion = QStringLiteral("us");   // "us", "au" or "world"

    static constexpr int kMaxFrontEnds = 6;
};

std::optional<RackConfig> loadRackConfig(const QString &path, QString *error);
std::optional<RackConfig> parseRackConfig(const QByteArray &json, QString *error);
// Writes the settings back, keeping any keys this version does not know.
bool saveRackConfig(const QString &path, const RackConfig &config, QString *error);

}  // namespace kr::rack
