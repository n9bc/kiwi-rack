// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: Hamlib's rigctld network protocol (TCP 4532), as pure functions
// (ADR 0015). Nice Rack asks in the extended form, a '+' before each command,
// so every answer is a block that names its command and ends in "RPRT n":
//   +f          get_freq:            / Frequency: 14074000 / RPRT 0
//   +m          get_mode:            / Mode: USB / Passband: 2400 / RPRT 0
//   +t          get_ptt:             / PTT: 0 / RPRT 0
//   +s          get_split_vfo:       / Split: 0 / TX VFO: VFOB / RPRT 0
//   +i          get_split_freq:      / TX Frequency: 14076000 / RPRT 0
//   +F 7151000  set_freq: 7151000    / RPRT 0
#pragma once

#include "radio/RadioLink.h"
#include "tci/TciParser.h"

#include <QHash>
#include <QString>
#include <QStringList>

namespace kr::radio::hamlib {

struct Reply {
    QString command;                    // "get_freq"
    QHash<QString, QString> values;     // "Frequency" -> "14074000"
    int result = 0;                     // RPRT: 0 ok, negative a Hamlib error
};

// Splits rigctld's text into complete answers; keeps a partial one for later.
class ReplyReader {
public:
    QList<Reply> feed(const QString &text);

private:
    QString pending_;
    Reply current_;
};

// The queries Nice Rack polls with, in order; get_split_freq only while split.
QString pollQueries(bool split);

// Follows the answers and reports the radio as TCI.
class Translator {
public:
    QList<kr::tci::Command> apply(const Reply &reply);
    // A TCI command from the Rack as rigctld commands (extended form).
    QStringList toHamlib(const kr::tci::Command &tci) const;
    bool split() const { return split_; }
    void reset();

private:
    QList<kr::tci::Command> state() const;

    double hz_ = 0.0, txHz_ = 0.0;
    QString mode_;
    double width_ = 0.0;
    bool split_ = false;
    bool ptt_ = false;
    TciDiff diff_;
};

}  // namespace kr::radio::hamlib
