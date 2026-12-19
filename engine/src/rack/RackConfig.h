// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the engine's settings file (JSON).
//
// {
//   "radio": "tci",                       tci, flex or hamlib (ADR 0015)
//   "tci": "ws://127.0.0.1:40001",
//   "flexAddress": "",                    empty: find the radio on the network
//   "hamlibAddress": "127.0.0.1:4532",    rigctld
//   "recordingsRoot": "~/Lyra/Rack",
//   "clientName": "KA0XYZ",
//   "hearingThresholdDb": 15,
//   "assumedDelaySeconds": 1.5,
//   "armed": false,
//   "frontEnds": [ { "name": "Twente", "host": "kiwi.example.org", "port": 8073,
//                    "manualGain": 50, "poweredOn": true } ]
// }
#pragma once

#include "radio/RadioLink.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

namespace kr::rack {

// How one Front End is listened to (Local DSP, plus the Kiwi's own noise blanker). None of it
// reaches a Recording or the Hearing test: during an Over every Front End is put back to the
// Master VFO's filter, medium AGC and no noise reduction (ADR 0007). Saved with the Front End.
struct ListenConfig {
    int nr = 0;               // 0 off, 1 NR (WDSP ANR), 2 NR2 (WDSP EMNR)
    bool notch = false;       // automatic notch (WDSP ANF); never in CW, where it would remove the signal
    bool nb = false;          // the Kiwi's own noise blanker (a Station-side Control, kept during Overs)
    bool snb = false;         // spectral noise blanker (WDSP SNBA)
    bool apf = false;         // CW peaking filter at the CW pitch (WDSP SPCW); CW only
    int apfGainDb = 6;        // the peaking filter's gain, 0-20 dB
    int widthHz = 0;          // 0: the Master VFO's filter; otherwise a narrower listening width
    int shiftHz = 0;          // passband shift of the listening filter
    int agc = 3;              // WDSP AGC: 0 off, 1 long, 2 slow, 3 medium, 4 fast
    int agcTopDb = 80;        // the AGC's most gain (WDSP AGC top, the faces' AGC-T knob), dB
    int squelch = 0;          // 0 off, 1-100: the squelch level
    int ritHz = 0;            // listening offset (RIT), Hz; the Kiwi is not retuned
    bool manualNotch = false; // one manual notch (WDSP notched bandpass) at notchHz
    int notchHz = 1000;       // the manual notch's audio pitch, Hz
    int notchWidthHz = 100;   // the manual notch's width, Hz
    int nbThreshold = 50;     // the Kiwi's noise blanker threshold, 0-100
    bool rit = false;
    // Automatic RF gain: lowers the Kiwi's manual gain when its I/Q clips and
    // raises it again when quiet, only between Overs.
    bool autoRf = false;
    bool operator==(const ListenConfig &) const = default;
};

struct FavoriteConfig {
    QString name;          // the user's name for the Favorite (file names use it)
    QString host;
    int port = 8073;
    int manualGain = 50;   // Kiwi manual gain, 0-120
    bool poweredOn = true;
    bool autoPick = false; // filled by Audition (ADR 0012) instead of pinned
    ListenConfig listen;   // stays with the Front End when its station changes
};

QJsonObject listenToJson(const ListenConfig &l);
// Reads the keys present in `o` over `base`; unknown or missing keys keep base's values.
ListenConfig listenFromJson(const QJsonObject &o, ListenConfig base = {});

// The placeholder callsign of a new rack.json. It has the form of a real
// callsign, so Nice Rack connects to no Kiwi until the user sets their own.
inline QString defaultClientName() { return QStringLiteral("KA0XYZ"); }
inline bool isCallsignSet(const QString &name) {
    return !name.trimmed().isEmpty() && name.trimmed().compare(defaultClientName(), Qt::CaseInsensitive) != 0;
}
// Trims the callsign the user typed; an empty one becomes defaultClientName().
QString normalizeClientName(const QString &name);

struct RackConfig {
    // Which radio program the Rack follows, and where (ADR 0015).
    kr::radio::Kind radio = kr::radio::Kind::Tci;
    QUrl tci = QUrl(QStringLiteral("ws://127.0.0.1:40001"));
    QString flexAddress;               // "host[:port]"; empty: the first FlexRadio heard on the network
    QString hamlibAddress = QStringLiteral("127.0.0.1:4532");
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
    QString homeGrid;                  // as typed in Settings; empty when set by "home" lat/lon
    QString directoryUrl;              // empty: the default directory
    double auditionRadiusMiles = 0.0;  // 0: no limit
    // Area Audition: the radius is measured from this grid square instead of home.
    QString auditionGrid;
    // One ear per area: Auto Front Ends at least this far apart (0: off).
    double auditionSpreadMiles = 0.0;
    // Kiwis behind the shared kiwisdr.com proxy refused every connection from
    // the user's Mac, so Audition skips them unless this is set.
    bool auditionUsesProxy = false;
    QString auditionRegion = QStringLiteral("us");   // "us", "au" or "world"
    // How a pressed AUDITION gets a signal (ADR 0014): "listen" (default), "manual" or "tune".
    // Automatic Auditions (band change, a radio set to Auto) always only listen.
    QString auditionTx = QStringLiteral("listen");
    int auditionBurstSeconds = 5;      // 2 to 10; the 10 s ceiling cannot be raised
    int tuneDrivePercent = 10;         // the radio's tune drive for TUNE Audition, 1 to 25
    bool tuneConfirmed = false;        // the user has agreed that TUNE Audition keys the radio

    static constexpr int kMaxFrontEnds = 6;
};

std::optional<RackConfig> loadRackConfig(const QString &path, QString *error);
std::optional<RackConfig> parseRackConfig(const QByteArray &json, QString *error);
// Writes the settings back, keeping any keys this version does not know.
bool saveRackConfig(const QString &path, const RackConfig &config, QString *error);

}  // namespace kr::rack
