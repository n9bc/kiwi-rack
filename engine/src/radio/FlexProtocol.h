// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the FlexRadio SmartSDR TCP API (port 4992), as pure functions
// (ADR 0015). Lines from the radio:
//   V1.4.0.0                      version
//   H5F3A2B10                     our client handle
//   R12|0|                        reply to command 12 (hex error, 0 = ok)
//   S5F3A2B10|slice 0 RF_frequency=14.074000 mode=USB filter_lo=100 ...
//   M10000001|message text        a message from the radio
// Commands to it are "C<seq>|<command>\n".
#pragma once

#include "radio/RadioLink.h"
#include "tci/TciParser.h"

#include <QHash>
#include <QMap>
#include <QString>
#include <QStringList>

namespace kr::radio::flex {

struct Line {
    enum Type { Unknown, Version, Handle, Reply, Status, Message } type = Unknown;
    QString handle;                     // H, S
    int seq = -1;                       // R
    quint32 error = 0;                  // R
    QStringList object;                 // S: {"slice", "0"}, {"interlock"}, {"transmit"}
    QHash<QString, QString> values;     // S: key=value pairs
    QString text;                       // V, M, R: the rest
};
Line parseLine(const QString &line);

// A radio found by its discovery broadcast (UDP 4992).
struct Found {
    QString ip;
    int port = 4992;
    QString model;          // FLEX-6600
    QString nickname;
    QString serial;
    bool valid() const { return !ip.isEmpty(); }
};
// Reads the key=value text of a discovery datagram (VITA-49 header included).
Found parseDiscovery(const QByteArray &datagram);

// Follows the radio's status lines and reports them as TCI: the active slice
// is receiver 0's VFO A, the transmit slice (when it is another one) is VFO B
// with split on, the interlock gives trx and the transmit object tune and
// tune_drive.
class Translator {
public:
    // Feeds one status line; returns what changed, as TCI commands.
    QList<kr::tci::Command> apply(const Line &line);
    // A TCI command from the Rack as SmartSDR commands (without "C<seq>|").
    QStringList toFlex(const kr::tci::Command &tci) const;
    // Which slice the Rack follows; -1 before the radio has reported one.
    int activeSlice() const;
    void reset();

private:
    struct Slice {
        double hz = 0.0;
        QString mode;
        double lo = 0.0, hi = 0.0;
        bool active = false, tx = false;
    };
    QList<kr::tci::Command> state() const;

    QMap<int, Slice> slices_;
    bool transmitting_ = false;
    bool tune_ = false;
    int tunePower_ = -1;
    double pitch_ = 600.0;
    TciDiff diff_;
};

}  // namespace kr::radio::flex
