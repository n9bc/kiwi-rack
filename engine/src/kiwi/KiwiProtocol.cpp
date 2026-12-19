// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "kiwi/KiwiProtocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QtEndian>

#include <algorithm>
#include <cmath>

namespace kr::kiwi {

QList<MsgParam> parseMsgBody(const QByteArray &body) {
    QList<MsgParam> out;
    const QList<QByteArray> items = body.trimmed().split(' ');
    for (const QByteArray &item : items) {
        if (item.isEmpty()) continue;
        MsgParam p;
        const qsizetype eq = item.indexOf('=');
        if (eq < 0) {
            p.name = QString::fromUtf8(item);
        } else {
            p.name = QString::fromUtf8(item.left(eq));
            p.value = QUrl::fromPercentEncoding(item.mid(eq + 1));
            p.hasValue = true;
        }
        out.append(p);
    }
    return out;
}

namespace {
constexpr int kTagSize = 3;
constexpr int kHeaderSize = 1 + 4 + 2;      // flags, sequence (LE), S-meter (BE)
constexpr int kGpsSize = 1 + 1 + 4 + 4;     // last solution, pad, seconds, nanoseconds (LE)
}  // namespace

std::optional<SndFrame> parseSndIq(const QByteArray &message) {
    if (message.size() < kTagSize + kHeaderSize + kGpsSize || !message.startsWith("SND"))
        return std::nullopt;
    const auto *p = reinterpret_cast<const uchar *>(message.constData()) + kTagSize;

    SndFrame f;
    f.flags = p[0];
    if (!(f.flags & kSndFlagStereo) || (f.flags & kSndFlagCompressed)) return std::nullopt;
    f.sequence = qFromLittleEndian<quint32>(p + 1);
    f.rssiDbm = 0.1 * qFromBigEndian<quint16>(p + 5) - 127.0;
    f.adcOverflow = f.flags & kSndFlagAdcOverflow;

    const uchar *g = p + kHeaderSize;
    f.lastGpsSolution = g[0];
    f.gpsSeconds = qFromLittleEndian<quint32>(g + 2);
    f.gpsNanoseconds = qFromLittleEndian<quint32>(g + 6);

    const uchar *s = g + kGpsSize;
    const qsizetype bytes = message.size() - (kTagSize + kHeaderSize + kGpsSize);
    const qsizetype pairs = bytes / 4;
    const bool little = f.flags & kSndFlagLittleEndian;
    f.iq.resize(size_t(pairs));
    for (qsizetype i = 0; i < pairs; ++i) {
        const qint16 iv = little ? qFromLittleEndian<qint16>(s + 4 * i) : qFromBigEndian<qint16>(s + 4 * i);
        const qint16 qv = little ? qFromLittleEndian<qint16>(s + 4 * i + 2) : qFromBigEndian<qint16>(s + 4 * i + 2);
        if (iv == 32767 || iv == -32768 || qv == 32767 || qv == -32768) f.clipped = true;
        f.iq[size_t(i)] = {float(iv), float(qv)};
    }
    return f;
}

QByteArray encodeSndIq(quint32 sequence, double rssiDbm,
                       const std::vector<std::complex<float>> &iq,
                       quint32 gpsSeconds, quint32 gpsNanoseconds, quint8 extraFlags) {
    QByteArray m(kTagSize + kHeaderSize + kGpsSize + qsizetype(iq.size()) * 4, '\0');
    auto *p = reinterpret_cast<uchar *>(m.data());
    std::copy_n("SND", 3, m.data());
    p += kTagSize;
    p[0] = quint8(kSndFlagStereo | extraFlags);
    qToLittleEndian<quint32>(sequence, p + 1);
    const double meter = std::clamp((rssiDbm + 127.0) * 10.0, 0.0, 65535.0);
    qToBigEndian<quint16>(quint16(std::lround(meter)), p + 5);
    uchar *g = p + kHeaderSize;
    g[0] = gpsSeconds ? 0 : 255;
    qToLittleEndian<quint32>(gpsSeconds, g + 2);
    qToLittleEndian<quint32>(gpsNanoseconds, g + 6);
    uchar *s = g + kGpsSize;
    auto to16 = [](float v) {
        return qint16(std::clamp<long>(std::lround(v), -32768, 32767));
    };
    for (size_t i = 0; i < iq.size(); ++i) {
        qToBigEndian<qint16>(to16(iq[i].real()), s + 4 * i);
        qToBigEndian<qint16>(to16(iq[i].imag()), s + 4 * i + 2);
    }
    return m;
}

QString authCommand() { return QStringLiteral("SET auth t=kiwi p="); }

QString identCommand(const QString &clientName) {
    return QStringLiteral("SET ident_user=%1")
        .arg(QString::fromUtf8(QUrl::toPercentEncoding(clientName)));
}

QString audioRateCommand(int inRate, int outRate) {
    return QStringLiteral("SET AR OK in=%1 out=%2").arg(inRate).arg(outRate);
}

QString iqModeCommand(double frequencyKHz, int halfWidthHz) {
    return QStringLiteral("SET mod=iq low_cut=%1 high_cut=%2 freq=%3")
        .arg(-halfWidthHz).arg(halfWidthHz).arg(frequencyKHz, 0, 'f', 3);
}

QString manualGainCommand(int manualGain) {
    return QStringLiteral("SET agc=0 hang=0 thresh=-100 slope=6 decay=1000 manGain=%1")
        .arg(manualGain);
}

QString compressionOffCommand() { return QStringLiteral("SET compression=0"); }
QString squelchOffCommand() { return QStringLiteral("SET squelch=0 max=0"); }
QString keepaliveCommand() { return QStringLiteral("SET keepalive"); }

QStringList noiseBlankerCommands(bool on, int gateUs, int threshold) {
    return {QStringLiteral("SET nb algo=1"),
            QStringLiteral("SET nb type=0 param=0 pval=%1").arg(gateUs),
            QStringLiteral("SET nb type=0 param=1 pval=%1").arg(threshold),
            QStringLiteral("SET nb type=0 en=%1").arg(on ? 1 : 0)};
}

QString getUsersCommand() { return QStringLiteral("SET GET_USERS"); }

QList<KiwiUser> parseUsers(const QString &json) {
    QList<KiwiUser> out;
    const QJsonArray a = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const QJsonValue &v : a) {
        const QJsonObject o = v.toObject();
        KiwiUser u;
        u.channel = o.value(u"i").toInt(-1);
        u.name = o.value(u"n").toString();
        u.frequencyHz = o.value(u"f").toDouble();
        u.limitType = o.value(u"rt").toInt();
        u.secondsLeft = o.value(u"rn").toInt();
        out.append(u);
    }
    return out;
}

std::optional<KiwiUser> findOwnUser(const QList<KiwiUser> &users, const QString &clientName,
                                    double frequencyHz) {
    std::optional<KiwiUser> best;
    for (const KiwiUser &u : users) {
        if (u.name != clientName) continue;
        if (!best || std::abs(u.frequencyHz - frequencyHz) < std::abs(best->frequencyHz - frequencyHz))
            best = u;
    }
    return best;
}

EndReason endReasonFor(const MsgParam &param) {
    const QString &n = param.name;
    if (n == u"too_busy" || n == u"redirect") return EndReason::Full;
    if (n == u"inactivity_timeout") return EndReason::InactivityTimeout;
    if (n == u"ip_limit") return EndReason::IpLimit;
    if (n == u"kiwi_kick") return EndReason::Kicked;
    if (n == u"down") return EndReason::Down;
    if (n == u"badp") {
        const int v = param.value.toInt();
        if (v == 1) return EndReason::PasswordRequired;
        if (v == 5) return EndReason::Full;          // one connection per IP
        if (v == 2 || v == 6) return EndReason::Down;    // try again later
        if (v != 0) return EndReason::Error;
    }
    return EndReason::None;
}

bool isTimeout(EndReason reason) {
    return reason == EndReason::InactivityTimeout || reason == EndReason::IpLimit ||
           reason == EndReason::Kicked;
}

QString toString(EndReason reason) {
    switch (reason) {
    case EndReason::None: return QStringLiteral("none");
    case EndReason::Full: return QStringLiteral("full");
    case EndReason::PasswordRequired: return QStringLiteral("password required");
    case EndReason::InactivityTimeout: return QStringLiteral("inactivity timeout");
    case EndReason::IpLimit: return QStringLiteral("IP time limit");
    case EndReason::Kicked: return QStringLiteral("kicked");
    case EndReason::Down: return QStringLiteral("down");
    case EndReason::Closed: return QStringLiteral("closed");
    case EndReason::Error: return QStringLiteral("error");
    }
    return {};
}

}  // namespace kr::kiwi
