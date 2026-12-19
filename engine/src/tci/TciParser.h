// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: TCI text commands ("name:arg1,arg2;"), as pure functions.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace kr::tci {

struct Command {
    QString name;          // lower case
    QStringList args;
    bool operator==(const Command &) const = default;
};

// Splits one TCI text frame into commands. A frame may hold several commands,
// each ending in ';'. Names are case-insensitive (TCI spec 2.1).
QList<Command> parse(const QString &frame);

// "true"/"false" argument.
bool argBool(const QString &arg);

}  // namespace kr::tci
