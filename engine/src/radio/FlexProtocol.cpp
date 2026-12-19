// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "radio/FlexProtocol.h"

#include <QRegularExpression>

#include <cmath>

namespace kr::radio::flex {

using kr::tci::Command;

Line parseLine(const QString &raw) {
    Line l;
    const QString s = raw.trimmed();
    if (s.isEmpty()) return l;
    const QChar t = s.front();
    const QString rest = s.mid(1);
    if (t == u'V') { l.type = Line::Version; l.text = rest; return l; }
    if (t == u'H') { l.type = Line::Handle; l.handle = rest; return l; }
    const int bar = rest.indexOf(u'|');
    if (bar < 0) return l;
    const QString head = rest.left(bar), body = rest.mid(bar + 1);
    if (t == u'R') {
        l.type = Line::Reply;
        bool ok = false;
        l.seq = head.toInt(&ok);
        if (!ok) l.seq = -1;
        const int bar2 = body.indexOf(u'|');
        l.error = (bar2 < 0 ? body : body.left(bar2)).toUInt(nullptr, 16);
        l.text = bar2 < 0 ? QString() : body.mid(bar2 + 1);
    } else if (t == u'M') {
        l.type = Line::Message;
        l.text = body;
    } else if (t == u'S') {
        l.type = Line::Status;
        l.handle = head;
        // The object's name comes first ("slice 0"), then key=value pairs.
        const QStringList words = body.split(u' ', Qt::SkipEmptyParts);
        bool inValues = false;
        for (const QString &w : words) {
            const int eq = w.indexOf(u'=');
            if (eq > 0) {
                inValues = true;
                l.values.insert(w.left(eq), w.mid(eq + 1));
            } else if (!inValues) {
                l.object << w;
            }
        }
    }
    return l;
}

Found parseDiscovery(const QByteArray &datagram) {
    // The text follows a binary VITA-49 header; nulls pad the end.
    QByteArray text = datagram;
    text.replace('\0', ' ');
    Found f;
    static const QRegularExpression kv(QStringLiteral("([A-Za-z_]+)=([^\\s]*)"));
    auto it = kv.globalMatch(QString::fromLatin1(text));
    while (it.hasNext()) {
        const auto m = it.next();
        const QString k = m.captured(1), v = m.captured(2);
        if (k == u"ip") f.ip = v;
        else if (k == u"port") f.port = v.toInt() > 0 ? v.toInt() : 4992;
        else if (k == u"model") f.model = v;
        else if (k == u"nickname") f.nickname = QString(v).replace(u'\x7f', u' ');
        else if (k == u"serial") f.serial = v;
    }
    return f;
}

static bool flag(const QString &v) { return v == u"1" || v.compare(u"true", Qt::CaseInsensitive) == 0; }

QList<Command> Translator::apply(const Line &l) {
    if (l.type != Line::Status || l.object.isEmpty()) return {};
    const QString &obj = l.object.front();
    const auto &v = l.values;
    if (obj == u"slice" && l.object.size() >= 2) {
        bool ok = false;
        const int id = l.object[1].toInt(&ok);
        if (!ok) return {};
        if (v.contains(QStringLiteral("in_use")) && !flag(v.value(QStringLiteral("in_use")))) {
            slices_.remove(id);
        } else {
            Slice &s = slices_[id];
            if (v.contains(QStringLiteral("RF_frequency"))) s.hz = v.value(QStringLiteral("RF_frequency")).toDouble() * 1e6;
            if (v.contains(QStringLiteral("mode"))) s.mode = v.value(QStringLiteral("mode")).toUpper();
            if (v.contains(QStringLiteral("filter_lo"))) s.lo = v.value(QStringLiteral("filter_lo")).toDouble();
            if (v.contains(QStringLiteral("filter_hi"))) s.hi = v.value(QStringLiteral("filter_hi")).toDouble();
            if (v.contains(QStringLiteral("active"))) {
                s.active = flag(v.value(QStringLiteral("active")));
                // Only one slice is active: the radio may report the others later.
                if (s.active)
                    for (auto it = slices_.begin(); it != slices_.end(); ++it)
                        if (it.key() != id) it->active = false;
            }
            if (v.contains(QStringLiteral("tx"))) s.tx = flag(v.value(QStringLiteral("tx")));
        }
    } else if (obj == u"interlock") {
        if (v.contains(QStringLiteral("state"))) {
            const QString st = v.value(QStringLiteral("state"));
            transmitting_ = st == u"TRANSMITTING" || st == u"UNKEY_REQUESTED";
        }
    } else if (obj == u"transmit") {
        if (v.contains(QStringLiteral("tune"))) tune_ = flag(v.value(QStringLiteral("tune")));
        if (v.contains(QStringLiteral("tunepower"))) tunePower_ = v.value(QStringLiteral("tunepower")).toInt();
        if (v.contains(QStringLiteral("pitch")) && v.value(QStringLiteral("pitch")).toDouble() > 0) pitch_ = v.value(QStringLiteral("pitch")).toDouble();
    } else {
        return {};
    }
    return diff_.changes(state());
}

int Translator::activeSlice() const {
    for (auto it = slices_.begin(); it != slices_.end(); ++it)
        if (it->active) return it.key();
    return slices_.isEmpty() ? -1 : slices_.firstKey();
}

QList<Command> Translator::state() const {
    QList<Command> out;
    if (tunePower_ >= 0) out << Command{QStringLiteral("tune_drive"), {"0", QString::number(tunePower_)}};
    out << Command{QStringLiteral("tune"), {"0", tune_ ? "true" : "false"}};
    const int a = activeSlice();
    if (a >= 0 && slices_[a].hz > 0) {
        const Slice &s = slices_[a];
        int txId = -1;
        for (auto it = slices_.begin(); it != slices_.end(); ++it)
            if (it->tx) { txId = it.key(); break; }
        const bool split = txId >= 0 && txId != a;
        out << Command{QStringLiteral("split_enable"), {"0", split ? "true" : "false"}};
        if (split && slices_[txId].hz > 0)
            out << Command{QStringLiteral("vfo"), {"0", "1", QString::number(qlonglong(std::llround(slices_[txId].hz)))}};
        ReceiverState rx;
        rx.hz = s.hz;
        rx.mode = s.mode;
        rx.lowHz = s.lo;
        rx.highHz = s.hi;
        rx.pitchHz = pitch_;
        out << tuningCommands(rx);
    }
    // trx last: the Master VFO reads tune when trx changes.
    out << Command{QStringLiteral("trx"), {"0", transmitting_ ? "true" : "false"}};
    return out;
}

QStringList Translator::toFlex(const Command &c) const {
    const QStringList &a = c.args;
    if (c.name == u"vfo" && a.size() >= 3 && a[0] == u"0" && a[1] == u"0") {
        const int s = activeSlice();
        if (s < 0) return {};
        return {QStringLiteral("slice tune %1 %2").arg(s).arg(a[2].toDouble() / 1e6, 0, 'f', 6)};
    }
    if (c.name == u"tune" && a.size() >= 2 && a[0] == u"0")
        return {QStringLiteral("transmit tune %1").arg(kr::tci::argBool(a[1]) ? 1 : 0)};
    if (c.name == u"tune_drive" && a.size() >= 2 && a[0] == u"0")
        return {QStringLiteral("transmit set tunepower=%1").arg(a[1].toInt())};
    return {};
}

void Translator::reset() {
    slices_.clear();
    transmitting_ = tune_ = false;
    tunePower_ = -1;
    pitch_ = 600.0;
    diff_.reset();
}

}  // namespace kr::radio::flex
