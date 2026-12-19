// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "record/OverFiles.h"

#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTimeZone>

namespace kr::record {

QString defaultRoot() { return QDir::home().filePath(QStringLiteral("Lyra/Rack")); }

QString expandHome(const QString &path) {
    if (path == u"~") return QDir::homePath();
    if (path.startsWith(u"~/")) return QDir::home().filePath(path.mid(2));
    return path;
}

QString overFolderName(const QDateTime &keyUpUtc, double frequencyHz) {
    return QStringLiteral("%1_%2kHz")
        .arg(keyUpUtc.toUTC().toString(QStringLiteral("yyyy-MM-dd_HHmmss'Z'")))
        .arg(frequencyHz / 1000.0, 0, 'f', 3);
}

QString safeFileName(const QString &name) {
    QString out;
    for (const QChar c : name) {
        // Keep letters, digits and a few separators; drop control characters,
        // path characters, and symbols such as emoji.
        if (c.isLetterOrNumber() || c == u' ' || c == u'-' || c == u'_' || c == u'.' ||
            c == u'(' || c == u')' || c == u',' || c == u'+' || c == u'&')
            out.append(c);
        else if (c == u'/' || c == u'\\' || c == u':' || c == u'|')
            out.append(u'-');
    }
    out = out.simplified();
    while (out.endsWith(u'.') || out.endsWith(u' ')) out.chop(1);
    while (out.startsWith(u'.')) out.remove(0, 1);
    // Windows reserves these names whatever the extension.
    static const QRegularExpression reserved(
        QStringLiteral("^(con|prn|aux|nul|com[1-9]|lpt[1-9])$"),
        QRegularExpression::CaseInsensitiveOption);
    if (reserved.match(out).hasMatch()) out.prepend(u'_');
    if (out.isEmpty()) out = QStringLiteral("Remote Receiver");
    return out.left(80);
}

QString uniqueBaseName(const QDir &dir, const QString &name) {
    const QString base = safeFileName(name);
    QString candidate = base;
    for (int n = 2; dir.exists(candidate + QStringLiteral(".wav")); ++n)
        candidate = QStringLiteral("%1 (%2)").arg(base).arg(n);
    return candidate;
}

QDateTime overTimeFromFolder(const QString &folderName) {
    QDateTime t = QDateTime::fromString(folderName.left(18), QStringLiteral("yyyy-MM-dd_HHmmss'Z'"));
    t.setTimeZone(QTimeZone::utc());
    return t;
}

int purgeNotHeard(const QString &root, const QDateTime &nowUtc, qint64 maxAgeSeconds) {
    int deleted = 0;
    const QDir rootDir(root);
    for (const QString &over : rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QDir notHeard(rootDir.filePath(over) + QLatin1Char('/') + QLatin1String(kNotHeardFolder));
        if (!notHeard.exists()) continue;
        const QDateTime when = overTimeFromFolder(over);
        if (!when.isValid() || when.secsTo(nowUtc) < maxAgeSeconds) continue;
        if (notHeard.removeRecursively()) ++deleted;
    }
    return deleted;
}

bool writeJson(const QString &path, const QJsonObject &object) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return true;
}

}  // namespace kr::record
