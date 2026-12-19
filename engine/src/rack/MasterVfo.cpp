// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "rack/MasterVfo.h"

#include <cmath>

namespace kr::rack {

using kr::tci::argBool;

MasterVfo::MasterVfo(QObject *parent) : QObject(parent) {}

void MasterVfo::apply(const kr::tci::Command &c) {
    const QStringList &a = c.args;
    bool changed = false;
    if (c.name == u"vfo" && a.size() >= 3 && a[0] == u"0") {
        const double hz = a[2].toDouble();
        if (a[1] == u"0") { changed = rxHz_ != hz; rxHz_ = hz; }
        else if (a[1] == u"1") { changed = vfoBHz_ != hz; vfoBHz_ = hz; }
    } else if (c.name == u"dds" && a.size() >= 2 && a[0] == u"0") {
        changed = ddsHz_ != a[1].toDouble();
        ddsHz_ = a[1].toDouble();
    } else if (c.name == u"modulation" && a.size() >= 2 && a[0] == u"0") {
        changed = mode_ != a[1].toUpper();
        mode_ = a[1].toUpper();
    } else if (c.name == u"rx_filter_band" && a.size() >= 3 && a[0] == u"0") {
        filterLow_ = a[1].toDouble();
        filterHigh_ = a[2].toDouble();
        changed = true;
    } else if (c.name == u"split_enable" && a.size() >= 2 && a[0] == u"0") {
        split_ = argBool(a[1]);
    } else if (c.name == u"tune_drive" && a.size() >= 2 && a[0] == u"0") {
        tuneDrive_ = a[1].toInt();
    } else if (c.name == u"tune" && a.size() >= 2 && a[0] == u"0") {
        tune_ = argBool(a[1]);
    } else if (c.name == u"trx" && a.size() >= 2 && a[0] == u"0") {
        trx_ = argBool(a[1]);
        // A tune carrier is not an Over.
        const bool over = trx_ && !tune_;
        if (over && !overActive_) {
            overActive_ = true;
            if (split_ && vfoBHz_ > 0) {
                current_ = compute(true);   // follow the transmit frequency
                emit tuningChanged(current_);
            }
            emit overStarted();
        } else if (!trx_ && overActive_) {
            overActive_ = false;
            emit overEnded();
            publish();     // apply anything held during the Over
        }
        return;
    }
    if (changed && !overActive_) publish();
}

Tuning MasterVfo::compute(bool forTransmit) const {
    Tuning t;
    t.modeName = mode_;
    t.filterLowHz = filterLow_;
    t.filterHighHz = filterHigh_;
    const double carrier = forTransmit ? vfoBHz_ : rxHz_;
    t.centerHz = carrier;
    // Some SDR programs send the filter edges of a sideband as positive
    // numbers in both USB and LSB. Mirror them onto the right side, or the
    // Rack would listen on the opposite sideband.
    const auto onSide = [&t](bool lower) {
        const double a = std::abs(t.filterLowHz), b = std::abs(t.filterHighHz);
        const double lo = std::min(a, b), hi = std::max(a, b);
        if (lower) { t.filterLowHz = -hi; t.filterHighHz = -lo; }
        else { t.filterLowHz = lo; t.filterHighHz = hi; }
    };
    // A data mode is plain upper or lower sideband to a receiver.
    if (mode_ == u"USB" || mode_ == u"DIGU") {
        t.mode = DemodMode::USB;
        if (t.filterHighHz <= 0) onSide(false);
    } else if (mode_ == u"LSB" || mode_ == u"DIGL") {
        t.mode = DemodMode::LSB;
        if (t.filterLowHz >= 0) onSide(true);
    } else if (mode_ == u"AM") {
        t.mode = DemodMode::AM;
    } else if (mode_ == u"CW" || mode_ == u"CWU" || mode_ == u"CWL") {
        // Lyra sends plain "CW" for both sidebands by default; the filter's
        // sign tells them apart (negative edges = lower sideband).
        const bool lower = mode_ == u"CWL" ||
                           (mode_ == u"CW" && filterLow_ + filterHigh_ < 0);
        t.mode = lower ? DemodMode::CWL : DemodMode::CWU;
        // Lyra's vfo is the carrier plus the CW pitch; dds is the carrier.
        if (!forTransmit && ddsHz_ > 0) t.centerHz = ddsHz_;
        else if (forTransmit) t.centerHz = carrier - 0.5 * (filterLow_ + filterHigh_);
    } else {
        t.supported = false;
    }
    return t;
}

void MasterVfo::publish() {
    if (rxHz_ <= 0) return;
    const Tuning t = compute(false);
    if (published_ && t == current_) return;
    published_ = true;
    current_ = t;
    emit tuningChanged(current_);
}

}  // namespace kr::rack
