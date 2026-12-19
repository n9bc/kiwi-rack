// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the link to the user's own radio (ADR 0015). The Rack speaks TCI
// to every radio: a link reports the radio's state as TCI commands (vfo,
// modulation, rx_filter_band, dds, split_enable, trx, tune, tune_drive) and
// takes the few TCI commands the Rack sends (vfo:0,0, tune:0, tune_drive:0),
// translating both ways for radios that speak something else.
#pragma once

#include "tci/TciParser.h"

#include <QHash>
#include <QObject>
#include <QString>

namespace kr::radio {

// The radio programs Nice Rack can follow; saved in rack.json as "radio".
enum class Kind { Tci, Flex, Hamlib };
QString kindName(Kind k);                       // "tci", "flex", "hamlib"
bool kindFromName(const QString &name, Kind *k);

class RadioLink : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    // Connects, and keeps reconnecting while the radio is away.
    virtual void open() = 0;
    // Sends one TCI command line, such as "vfo:0,0,7151000;". Dropped while not connected.
    virtual void send(const QString &tciLine) = 0;
    // The radio can key a tune carrier on request (TUNE Audition).
    virtual bool canTune() const { return true; }
    // What the link is talking to, for the log and Settings ("FLEX-6600 at 192.168.1.20").
    virtual QString describe() const = 0;
    bool isConnected() const { return connected_; }

signals:
    void command(const kr::tci::Command &command);
    void connectedChanged(bool connected);

protected:
    void setConnected(bool c) {
        if (connected_ == c) return;
        connected_ = c;
        emit connectedChanged(c);
    }

private:
    bool connected_ = false;
};

// Turns a radio's full state, given as TCI commands, into only the commands
// whose value changed since the last call. Lets a polled or status-based
// radio report like a TCI server, which sends only changes.
class TciDiff {
public:
    QList<kr::tci::Command> changes(const QList<kr::tci::Command> &state);
    void reset() { last_.clear(); }

private:
    QHash<QString, QStringList> last_;      // "name:arg0[,arg1]" key -> args
};

// Builds the TCI commands that describe one receiver's tuning. `hz` is the
// frequency the radio shows; `lowHz`/`highHz` its filter relative to that
// (Flex style), or 0/0 with `widthHz` for a radio that reports only a width
// (Hamlib). CW follows Lyra's form (MasterVfo): dds is the carrier the Kiwi
// centres on, `pitchHz` below (CWU) or above (CWL) the shown frequency.
struct ReceiverState {
    double hz = 0.0;
    QString mode;                // USB, LSB, CW, CWU, CWL, AM, DIGU, DIGL, ... as the radio names it
    double lowHz = 0.0, highHz = 0.0;
    double widthHz = 0.0;
    double pitchHz = 600.0;
};
QList<kr::tci::Command> tuningCommands(const ReceiverState &rx);

}  // namespace kr::radio
