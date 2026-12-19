// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: where an Over's Recordings go and what they are called (ADR 0006).
//
//   ~/Lyra/Rack/2026-12-14_153012Z_14230.000kHz/<Remote Receiver>.wav
//                                               <Remote Receiver>.json
//                                               Not heard/...   (deleted after 24 h)
#pragma once

#include <QDateTime>
#include <QDir>
#include <QJsonObject>
#include <QString>

namespace kr::record {

inline constexpr char kNotHeardFolder[] = "Not heard";

// The default recordings root: ~/Lyra/Rack, a sibling of Lyra's own
// recordings folder (Lyra counts that one against its storage cap).
QString defaultRoot();

// Expands a leading "~/".
QString expandHome(const QString &path);

// "YYYY-MM-DD_HHMMSSZ_<freq>kHz", with the frequency in kHz to 1 Hz.
QString overFolderName(const QDateTime &keyUpUtc, double frequencyHz);

// A Remote Receiver name made safe as a file name on macOS and Windows.
QString safeFileName(const QString &name);

// Picks "<name>.wav" in `dir`, adding " (2)" etc. if that name is taken.
QString uniqueBaseName(const QDir &dir, const QString &name);

// Deletes "Not heard" folders whose Over is older than maxAgeSeconds.
// Returns how many it deleted.
int purgeNotHeard(const QString &root, const QDateTime &nowUtc, qint64 maxAgeSeconds = 24 * 3600);

// Parses the key-up time back out of an Over folder name.
QDateTime overTimeFromFolder(const QString &folderName);

bool writeJson(const QString &path, const QJsonObject &object);

}  // namespace kr::record
