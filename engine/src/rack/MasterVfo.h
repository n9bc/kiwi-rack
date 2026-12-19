// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack: the Master VFO, built from the SDR program's TCI messages.
//
// Rules (HANDOFF, ADR 0003):
//  - Modes: USB, LSB, CW and AM only. Anything else is "not supported".
//  - CW: the Kiwi is centred on the carrier (`dds`; Lyra's `vfo` includes the
//    CW pitch), and the sideband comes from the sign of the filter edges.
//  - A key-up caused by TUNE is not an Over.
//  - The Master VFO does not move during an Over: changes are held until unkey.
//  - Split: while keyed, the Rack follows the transmit frequency (VFO B).
#pragma once

#include "tci/TciParser.h"

#include <QObject>
#include <QString>

namespace kr::rack {

// WDSP's receive modes (RXA.h enum rxaMode).
enum class DemodMode { LSB = 0, USB = 1, CWL = 3, CWU = 4, AM = 6 };

struct Tuning {
    double centerHz = 0.0;     // where the Kiwi's I/Q is centred
    DemodMode mode = DemodMode::USB;
    double filterLowHz = 100.0;    // relative to centerHz
    double filterHighHz = 2800.0;
    bool supported = true;     // false: a mode the Rack does not handle
    QString modeName;          // as the SDR program sent it
    bool operator==(const Tuning &) const = default;
};

class MasterVfo : public QObject {
    Q_OBJECT
public:
    explicit MasterVfo(QObject *parent = nullptr);

    void apply(const kr::tci::Command &command);

    Tuning tuning() const { return current_; }
    bool keyed() const { return overActive_; }
    // The radio is transmitting (an Over or a tune carrier), and tuning.
    bool transmitting() const { return trx_; }
    bool tuneOn() const { return tune_; }
    // The radio's tune drive (TCI tune_drive), -1 until it reports one.
    int tuneDrive() const { return tuneDrive_; }
    // The radio's split switch.
    bool split() const { return split_; }
    bool known() const { return rxHz_ > 0; }
    // The frequency the SDR program shows (TCI vfo:0,0).
    double displayHz() const { return rxHz_; }

signals:
    void tuningChanged(const kr::rack::Tuning &tuning);
    void overStarted();
    void overEnded();

private:
    Tuning compute(bool forTransmit) const;
    void publish();

    // Raw state from TCI.
    double rxHz_ = 0.0;        // vfo:0,0
    double vfoBHz_ = 0.0;      // vfo:0,1
    double ddsHz_ = 0.0;       // dds:0
    QString mode_ = QStringLiteral("USB");
    double filterLow_ = 100.0;
    double filterHigh_ = 2800.0;
    bool split_ = false;
    bool trx_ = false;
    bool tune_ = false;
    int tuneDrive_ = -1;

    bool overActive_ = false;
    Tuning current_;
    bool published_ = false;
};

}  // namespace kr::rack
