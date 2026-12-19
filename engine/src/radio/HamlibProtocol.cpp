// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "radio/HamlibProtocol.h"

#include <cmath>

namespace kr::radio::hamlib {

using kr::tci::Command;

QList<Reply> ReplyReader::feed(const QString &text) {
    pending_ += text;
    QList<Reply> out;
    int nl;
    while ((nl = pending_.indexOf(u'\n')) >= 0) {
        const QString line = pending_.left(nl).trimmed();
        pending_.remove(0, nl + 1);
        if (line.isEmpty()) continue;
        if (line.startsWith(u"RPRT ")) {
            current_.result = line.mid(5).toInt();
            out << current_;
            current_ = Reply{};
            continue;
        }
        const int colon = line.indexOf(u':');
        if (colon < 0) continue;
        const QString key = line.left(colon).trimmed(), value = line.mid(colon + 1).trimmed();
        // The first line of a block names the command ("get_freq:" or "set_freq: 7151000").
        if (current_.command.isEmpty() && current_.values.isEmpty() && key.contains(u'_') && !key.contains(u' '))
            current_.command = key;
        else
            current_.values.insert(key, value);
    }
    return out;
}

QString pollQueries(bool split) {
    return split ? QStringLiteral("+f\n+m\n+t\n+s\n+i\n") : QStringLiteral("+f\n+m\n+t\n+s\n");
}

QList<Command> Translator::apply(const Reply &r) {
    if (r.result != 0) return {};
    const auto &v = r.values;
    if (r.command == u"get_freq" && v.contains(QStringLiteral("Frequency"))) {
        hz_ = v.value(QStringLiteral("Frequency")).toDouble();
    } else if (r.command == u"get_mode" && v.contains(QStringLiteral("Mode"))) {
        mode_ = v.value(QStringLiteral("Mode")).toUpper();
        width_ = v.value(QStringLiteral("Passband")).toDouble();
    } else if (r.command == u"get_ptt" && v.contains(QStringLiteral("PTT"))) {
        ptt_ = v.value(QStringLiteral("PTT")).toInt() != 0;
    } else if (r.command == u"get_split_vfo" && v.contains(QStringLiteral("Split"))) {
        split_ = v.value(QStringLiteral("Split")).toInt() != 0;
    } else if (r.command == u"get_split_freq" && v.contains(QStringLiteral("TX Frequency"))) {
        txHz_ = v.value(QStringLiteral("TX Frequency")).toDouble();
    } else {
        return {};
    }
    return diff_.changes(state());
}

QList<Command> Translator::state() const {
    QList<Command> out;
    if (hz_ > 0 && !mode_.isEmpty()) {
        out << Command{QStringLiteral("split_enable"), {"0", split_ ? "true" : "false"}};
        if (split_ && txHz_ > 0)
            out << Command{QStringLiteral("vfo"), {"0", "1", QString::number(qlonglong(std::llround(txHz_)))}};
        ReceiverState rx;
        rx.hz = hz_;
        rx.mode = mode_;
        rx.widthHz = width_;
        out << tuningCommands(rx);
    }
    out << Command{QStringLiteral("trx"), {"0", ptt_ ? "true" : "false"}};
    return out;
}

QStringList Translator::toHamlib(const Command &c) const {
    const QStringList &a = c.args;
    if (c.name == u"vfo" && a.size() >= 3 && a[0] == u"0" && a[1] == u"0")
        return {QStringLiteral("+F %1").arg(qlonglong(std::llround(a[2].toDouble())))};
    // Hamlib has no common tune carrier; RadioLink::canTune() is false.
    return {};
}

void Translator::reset() {
    hz_ = txHz_ = width_ = 0.0;
    mode_.clear();
    split_ = ptt_ = false;
    diff_.reset();
}

}  // namespace kr::radio::hamlib
