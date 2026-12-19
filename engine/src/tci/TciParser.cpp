// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "tci/TciParser.h"

namespace kr::tci {

QList<Command> parse(const QString &frame) {
    QList<Command> out;
    const QStringList parts = frame.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &raw : parts) {
        const QString part = raw.trimmed();
        if (part.isEmpty()) continue;
        Command c;
        const qsizetype colon = part.indexOf(QLatin1Char(':'));
        c.name = (colon < 0 ? part : part.left(colon)).trimmed().toLower();
        if (colon >= 0) {
            for (const QString &a : part.mid(colon + 1).split(QLatin1Char(',')))
                c.args.append(a.trimmed());
        }
        out.append(c);
    }
    return out;
}

bool argBool(const QString &arg) { return arg.compare(u"true", Qt::CaseInsensitive) == 0; }

}  // namespace kr::tci
