// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "radio/RadioLink.h"

#include <cmath>

namespace kr::radio {

using kr::tci::Command;

QString kindName(Kind k) {
    switch (k) {
    case Kind::Flex: return QStringLiteral("flex");
    case Kind::Hamlib: return QStringLiteral("hamlib");
    case Kind::Tci: break;
    }
    return QStringLiteral("tci");
}

bool kindFromName(const QString &name, Kind *k) {
    const QString n = name.trimmed().toLower();
    if (n == u"tci") *k = Kind::Tci;
    else if (n == u"flex") *k = Kind::Flex;
    else if (n == u"hamlib") *k = Kind::Hamlib;
    else return false;
    return true;
}

QList<Command> TciDiff::changes(const QList<Command> &state) {
    QList<Command> out;
    for (const Command &c : state) {
        // vfo:0,0 and vfo:0,1 are different values; everything else is keyed by receiver.
        QString key = c.name;
        const int keyArgs = c.name == u"vfo" ? 2 : 1;
        for (int i = 0; i < keyArgs && i < c.args.size(); ++i) key += u':' + c.args[i];
        auto it = last_.find(key);
        if (it != last_.end() && *it == c.args) continue;
        last_.insert(key, c.args);
        out.append(c);
    }
    return out;
}

static QString num(double v) { return QString::number(qlonglong(std::llround(v))); }

QList<Command> tuningCommands(const ReceiverState &rx) {
    const auto cmd = [](const char *name, QStringList args) { return Command{QString::fromLatin1(name), args}; };
    QString mode = rx.mode.trimmed().toUpper();
    double lo = rx.lowHz, hi = rx.highHz;
    const bool widthOnly = lo == 0.0 && hi == 0.0;
    const double width = widthOnly ? rx.widthHz : std::abs(hi - lo);
    QList<Command> out;
    if (mode == u"CW" || mode == u"CWU" || mode == u"CWL" || mode == u"CWR") {
        // CWR (Hamlib) is CW on the lower sideband.
        const bool lower = mode == u"CWL" || mode == u"CWR";
        const double w = width > 0 ? width : 500.0;
        const double pitch = rx.pitchHz > 0 ? rx.pitchHz : 600.0;
        const double carrier = lower ? rx.hz + pitch : rx.hz - pitch;
        lo = lower ? -(pitch + w / 2) : pitch - w / 2;
        hi = lower ? -(pitch - w / 2) : pitch + w / 2;
        out << cmd("modulation", {"0", lower ? "CWL" : "CWU"})
            << cmd("rx_filter_band", {"0", num(lo), num(hi)})
            << cmd("dds", {"0", num(carrier)});
    } else {
        // Hamlib's packet modes are the data sidebands.
        if (mode == u"PKTUSB") mode = QStringLiteral("DIGU");
        else if (mode == u"PKTLSB") mode = QStringLiteral("DIGL");
        else if (mode == u"SAM") mode = QStringLiteral("AM");
        if (widthOnly) {
            const double w = width > 0 ? width : (mode == u"AM" ? 6000.0 : 2700.0);
            if (mode == u"AM") { lo = -w / 2; hi = w / 2; }
            else if (mode == u"LSB" || mode == u"DIGL") { lo = -(w + 100); hi = -100; }
            else { lo = 100; hi = w + 100; }
        }
        out << cmd("modulation", {"0", mode})
            << cmd("rx_filter_band", {"0", num(lo), num(hi)})
            << cmd("dds", {"0", num(rx.hz)});
    }
    out << cmd("vfo", {"0", "0", num(rx.hz)});
    return out;
}

}  // namespace kr::radio
