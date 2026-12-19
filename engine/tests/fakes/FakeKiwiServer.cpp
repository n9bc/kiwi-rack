// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
#include "fakes/FakeKiwiServer.h"

#include "kiwi/KiwiProtocol.h"

#include <QDateTime>
#include <QTimeZone>

#include <cmath>
#include <utility>

namespace kr::test {

FakeKiwiServer::FakeKiwiServer(QObject *parent)
    : QObject(parent), server_(QStringLiteral("fake-kiwi"), QWebSocketServer::NonSecureMode) {
    // Every address (IPv4 and IPv6), so tests can name one fake Kiwi
    // "localhost" and another "127.0.0.1" as two separate sites.
    server_.listen(QHostAddress::LocalHost, 0);
    connect(&server_, &QWebSocketServer::newConnection, this, &FakeKiwiServer::onNewConnection);
    timer_.setInterval(10);
    connect(&timer_, &QTimer::timeout, this, &FakeKiwiServer::stream);
}

FakeKiwiServer::~FakeKiwiServer() {
    timer_.stop();
    if (QWebSocket *c = std::exchange(client_, nullptr)) {
        c->disconnect(this);
        c->abort();
        delete c;
    }
    server_.close();
}

void FakeKiwiServer::onNewConnection() {
    QWebSocket *s = server_.nextPendingConnection();
    if (client_) {          // one channel is enough for these tests
        s->sendBinaryMessage("MSG too_busy=1");
        s->close();
        s->deleteLater();
        return;
    }
    client_ = s;
    connect(s, &QWebSocket::textMessageReceived, this, &FakeKiwiServer::onText);
    connect(s, &QWebSocket::disconnected, this, [this, s] {
        timer_.stop();
        if (client_ == s) client_ = nullptr;
        s->deleteLater();
    });
}

void FakeKiwiServer::onText(const QString &text) {
    received_.append(text);
    if (text.startsWith(u"SET auth")) {
        if (!refusal_.isEmpty()) {
            sendMsg(refusal_);
            return;
        }
        sendMsg(QStringLiteral("audio_rate=%1").arg(rate_));
        sendMsg(QStringLiteral("sample_rate=%1").arg(double(rate_) + 1.188, 0, 'f', 3));
    } else if (text.startsWith(u"SET mod=iq")) {
        const qsizetype at = text.indexOf(u"freq=");
        tunedKHz_ = text.mid(at + 5).toDouble();
        if (!timer_.isActive()) {
            clock_.start();
            samplesSent_ = 0;
            timer_.start();
        }
    }
}

void FakeKiwiServer::sendMsg(const QString &msg) {
    sendBinary(QByteArrayLiteral("MSG ") + msg.toUtf8());
}

void FakeKiwiServer::sendBinary(const QByteArray &b) {
    if (client_) client_->sendBinaryMessage(b);
}

void FakeKiwiServer::stream() {
    if (!client_) return;
    std::normal_distribution<double> gauss(0.0, noiseRms_ / std::sqrt(2.0));
    const double offset = toneHz_ - tunedKHz_ * 1000.0;
    const double dphi = 2.0 * M_PI * offset / rate_;
    while (samplesSent_ + kBlock <= clock_.elapsed() * rate_ / 1000) {
        std::vector<std::complex<float>> iq(kBlock);
        for (auto &s : iq) {
            std::complex<double> v(gauss(rng_), gauss(rng_));
            if (toneOn_) v += toneAmp_ * std::polar(1.0, phase_);
            phase_ = std::fmod(phase_ + dphi, 2.0 * M_PI);
            s = std::complex<float>(v);
        }
        quint32 gpsSec = 0, gpsNsec = 0;
        if (gps_) {
            // GPS time of week of the first sample, as if it was sent 0.5 s ago.
            static const QDateTime epoch(QDate(1980, 1, 6), QTime(0, 0), QTimeZone::utc());
            const double t = epoch.msecsTo(QDateTime::currentDateTimeUtc()) / 1000.0 + 18.0 -
                             0.5 - double(kBlock) / rate_;
            const double tow = std::fmod(t, 604800.0);
            gpsSec = quint32(tow);
            gpsNsec = quint32((tow - gpsSec) * 1e9);
        }
        sendBinary(kr::kiwi::encodeSndIq(seq_++, -110.0, iq, gpsSec, gpsNsec));
        samplesSent_ += kBlock;
    }
}

}  // namespace kr::test
